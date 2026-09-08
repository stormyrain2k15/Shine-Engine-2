#include "TW2012/Zone/Server.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/ClientRequestTrace.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/XorCipher.h"
#include "Protocol/TW2012/ZonePackets.h"
#include "Protocol/TW2012/ZoneS2SPackets.h"
#include "TW2012/Zone/MapLoginParameterData.h"
#include "TW2012/Zone/MidMapCatalog.h"
#include "TW2012/Zone/NpcInteractionState.h"
#include "TW2012/Zone/NpcMerchantMenu.h"
#include "TW2012/Zone/PlayerSession.h"
#include "TW2012/Zone/ShnFileChecksum.h"
#include "TW2012/Zone/WorldInteraction.h"
#include "TW2012/Zone/WorldVisibility.h"

#include <array>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <thread>
#include <utility>
#include <vector>

namespace Shine::TW2012::Zone {
namespace {

template <std::size_t N>
std::string FixedText(const std::array<Byte, N>& bytes) {
    std::string out;
    for (const auto byte : bytes) {
        if (byte == 0) break;
        out.push_back(static_cast<char>(byte));
    }
    return out;
}

std::filesystem::path ResolveWorldDataRoot(const Config& config) {
    const auto serverLayout = std::filesystem::path(config.shnDataRoot) / "World";
    if (std::filesystem::exists(serverLayout / "ChrCommon.txt")) return serverLayout;

    const auto packaged = std::filesystem::current_path() / "World";
    if (std::filesystem::exists(packaged / "ChrCommon.txt")) return packaged;
    return serverLayout;
}

const char* ShopPacketName(std::string_view argument) {
    if (argument == "Weapon") return "NC_MENU_SHOPOPENTABLE_WEAPON_CMD";
    if (argument == "Skill") return "NC_MENU_SHOPOPENTABLE_SKILL_CMD";
    return "NC_MENU_SHOPOPENTABLE_ITEM_CMD";
}

}

std::uint16_t Server::MakeXorPosition() {
    thread_local std::mt19937 generator(std::random_device{}());
    std::uniform_int_distribution<unsigned> distribution(
        0, static_cast<unsigned>(Protocol::TW2012::XorCipher::kTableSize - 1));
    return static_cast<std::uint16_t>(distribution(generator));
}

std::uint16_t Server::NextPlayerHandle() {
    for (;;) {
        const auto value = nextPlayerHandle_.fetch_add(1);
        const auto handle = static_cast<std::uint16_t>(value & 0xFFFFU);
        if (handle != 0 && handle != 0xFFFFU) return handle;
    }
}

Server::Server(const Config& config)
    : config_(config),
      playerServer_(config_.playerBindAddress, config_.playerPort) {}

void Server::Run() {
    Log("accepting TW2012 zone player connections on " +
        config_.playerBindAddress + ':' + std::to_string(config_.playerPort));
    Log("WMS target=" + config_.worldManagerHost + ':' +
        std::to_string(config_.worldManagerPort) + " identity=6->5 world=" +
        std::to_string(config_.worldId) + " zone=" + std::to_string(config_.zoneId));
    Log("SHN file check root=" + std::filesystem::absolute(config_.shnDataRoot).string() +
        " files=" + std::to_string(kCheckedShnFileCount));

    const auto worldDataRoot = ResolveWorldDataRoot(config_);
    Log("World parameter root=" + std::filesystem::absolute(worldDataRoot).string());

    auto spawnCatalog = Data::WorldSpawnCatalog::Load(std::filesystem::path(config_.shnDataRoot));
    if (!spawnCatalog.ok()) {
        Log("Hero spawn catalog unavailable: " + spawnCatalog.error() +
            "; world visibility disabled; proven login path remains active");
    } else {
        worldSpawns_ = std::make_unique<Data::WorldSpawnCatalog>(
            std::move(spawnCatalog).value());
        Log("Hero spawn catalog loaded maps=" + std::to_string(worldSpawns_->mapCount()) +
            " entities=" + std::to_string(worldSpawns_->spawnCount()) +
            " unresolved=" + std::to_string(worldSpawns_->unresolvedNames().size()) +
            " source=" + std::filesystem::absolute(config_.shnDataRoot).string());
        for (const auto& name : worldSpawns_->unresolvedNames()) {
            Log("Hero spawn unresolved MobInfo name=" + name + "; skipped for presentation");
        }
    }

    auto ownership = Data::ZoneOwnershipCatalog::Load(
        worldDataRoot / "Field.txt", "Fiesta", config_.zoneId);
    if (!ownership.ok()) {
        Log("Zone ownership catalog unavailable: " + ownership.error() +
            "; map ownership checks disabled; retail 0x180F remains frozen");
    } else {
        zoneOwnership_ = std::make_unique<Data::ZoneOwnershipCatalog>(
            std::move(ownership).value());
        Log("Zone ownership catalog loaded zone=" + std::to_string(config_.zoneId) +
            " base_maps=" + std::to_string(zoneOwnership_->maps().size()) +
            " expanded_maps=" + std::to_string(zoneOwnership_->expandedMapNames().size()) +
            " source=" + (worldDataRoot / "Field.txt").string() +
            "; retail 0x180F advertisement unchanged");
    }

    auto commerce = Data::NpcCommerceCatalog::Load(std::filesystem::path(config_.shnDataRoot));
    if (!commerce.ok()) {
        Log("NPC commerce catalog unavailable: " + commerce.error() +
            "; NPC dialogs remain available but server-backed shops are disabled");
    } else {
        npcCommerce_ = std::make_unique<Data::NpcCommerceCatalog>(
            std::move(commerce).value());
        Log("NPC commerce catalog loaded merchants=" + std::to_string(npcCommerce_->npcCount()) +
            " entries=" + std::to_string(npcCommerce_->entryCount()) +
            " unresolved=" + std::to_string(npcCommerce_->unresolvedCount()) +
            " source=" + (std::filesystem::path(config_.shnDataRoot) / "NPCItemList").string());
    }

    std::vector<Protocol::TW2012::MidMapInfo> midMaps;
    auto midCatalog = LoadMidMapCatalog(worldDataRoot / "Field.txt", "Fiesta");
    if (!midCatalog.ok()) {
        Log("MID Field catalog unavailable: " + midCatalog.error() +
            "; WMS bootstrap will answer only the proven empty set");
    } else {
        midMaps = std::move(midCatalog).value();
        Log("MID Field catalog loaded maps=" + std::to_string(midMaps.size()) +
            " nation=Fiesta source=" + (worldDataRoot / "Field.txt").string());
    }

    worldManagerBootstrap_ =
        std::make_unique<WorldManagerBootstrapClient>(config_, std::move(midMaps));
    worldManagerBootstrap_->Start();

    for (;;) {
        auto accepted = playerServer_.Accept();
        if (!accepted.ok()) {
            Log("player accept failed: " + accepted.error());
            continue;
        }

        std::thread([this, connection = std::move(accepted).value()]() mutable {
            ServePlayer(std::move(connection));
        }).detach();
    }
}

void Server::ServePlayer(std::unique_ptr<Net::TcpConnection> connection) {
    using namespace Protocol::TW2012;

    const auto xorPosition = MakeXorPosition();
    PlayerSession session(xorPosition);
    NpcInteractionState npcInteraction;
    std::string activeMap;
    std::uint16_t activePlayerHandle{};
    bool worldPopulationSent = false;
    std::vector<VisibleWorldEntity> visibleEntities;
    Log("player connected; sending SEED_ACK");

    auto started = session.Start();
    if (!started.ok()) {
        Log("player session start failed: " + started.error());
        connection->Close();
        Log("player disconnected");
        return;
    }

    auto seedAck = Protocol::DecodeFrame(started.value());
    if (!seedAck.ok()) {
        Log("internal SEED_ACK decode failed: " + seedAck.error());
        connection->Close();
        Log("player disconnected");
        return;
    }

    Log(FormatServerTransmitTrace(seedAck.value(), started.value()));
    connection->Send(started.value());
    if (!connection->IsOpen()) {
        Log("SEED_ACK send failed");
        Log("player disconnected");
        return;
    }
    Log("SEED_ACK sent xor_position=" + std::to_string(xorPosition) +
        "; awaiting encrypted request");

    std::array<Byte, 4096> buffer{};
    while (connection->IsOpen()) {
        auto received = connection->Receive(buffer);
        if (!received.ok()) {
            Log("player receive failed: " + received.error());
            break;
        }
        if (received.value() == 0) break;

        const ByteView raw(buffer.data(), received.value());
        Log(FormatClientRawTrace(raw));

        auto update = session.Push(raw);
        if (!update.ok()) {
            Log("player protocol receive error: " + update.error());
            connection->Close();
            break;
        }

        for (const auto& frame : update.value().frames) {
            Log(FormatClientRequestTrace(frame));
            Log(FormatClientPayloadTrace(frame, false));

            std::ostringstream opcodeText;
            opcodeText << "player opcode=0x" << std::hex << std::uppercase
                       << static_cast<unsigned>(frame.opcode)
                       << " payload=" << std::dec << frame.payload.size();
            Log(opcodeText.str());

            if (frame.opcode == kBattleTargetRequest.wire) {
                auto handle = ParseWorldObjectHandle(frame.payload);
                if (!handle.ok()) {
                    Log("WORLD TARGET invalid 0x2401 payload: " + handle.error());
                    continue;
                }

                const auto* entity = FindVisibleWorldEntity(visibleEntities, handle.value());
                if (!entity) {
                    Log("WORLD TARGET handle=" + std::to_string(handle.value()) +
                        " not found in current visible entity set");
                    continue;
                }

                auto target = BuildTargetInfoFrame(*entity);
                if (!target.ok()) {
                    Log("WORLD TARGET build failed: " + target.error());
                    continue;
                }
                auto encoded = Protocol::EncodeFrame(target.value());
                if (!encoded.ok()) {
                    Log("WORLD TARGET frame encode failed: " + encoded.error());
                    continue;
                }

                Log("SERVER TX opcode=0x2402 NC_BAT_TARGETINFO_CMD handle=" +
                    std::to_string(entity->handle) +
                    " name=" + entity->spawn.sourceName +
                    " hp=" + std::to_string(entity->spawn.maxHp) +
                    " sp=" + std::to_string(entity->spawn.maxSp) +
                    " payload=22");
                connection->Send(encoded.value());
                continue;
            }

            if (frame.opcode == kNpcClick.wire) {
                auto handle = ParseWorldObjectHandle(frame.payload);
                if (!handle.ok()) {
                    Log("NPC INTERACT invalid 0x200A payload: " + handle.error());
                    continue;
                }

                const auto* entity = FindVisibleWorldEntity(visibleEntities, handle.value());
                if (!entity) {
                    Log("NPC INTERACT handle=" + std::to_string(handle.value()) +
                        " not found in current visible entity set");
                    continue;
                }
                if (entity->spawn.kind != Data::WorldVisualSpawnKind::Npc) {
                    Log("NPC INTERACT handle=" + std::to_string(handle.value()) +
                        " name=" + entity->spawn.sourceName + " ignored: entity is not ShineNPC");
                    continue;
                }

                Log("NPC INTERACT handle=" + std::to_string(entity->handle) +
                    " name=" + entity->spawn.sourceName +
                    " menu=" + std::to_string(entity->spawn.npcMenu ? 1 : 0) +
                    " role=" + entity->spawn.npcRole +
                    " arg0=" + entity->spawn.npcRoleArg0);

                if (entity->spawn.npcRole == "Gate" && worldSpawns_) {
                    const auto links = worldSpawns_->linksForArgument(entity->spawn.npcRoleArg0);
                    Log("GATE LINK argument=" + entity->spawn.npcRoleArg0 +
                        " destinations=" + std::to_string(links.size()) +
                        " execution=deferred-until-exact-WMS-link-contract");
                    for (std::size_t i = 0; i < links.size(); ++i) {
                        const auto& link = links[i];
                        Log("GATE LINK destination=" + std::to_string(i + 1U) + '/' +
                            std::to_string(links.size()) +
                            " mapServer=" + link.mapServer +
                            " mapClient=" + link.mapClient +
                            " x=" + std::to_string(link.x) +
                            " y=" + std::to_string(link.y) +
                            " dir=" + std::to_string(link.direction) +
                            " level=" + std::to_string(link.levelFrom) + '-' +
                            std::to_string(link.levelTo) +
                            " party=" + std::to_string(link.party ? 1 : 0));
                    }
                }

                if (entity->spawn.npcMenu) {
                    npcInteraction.Begin(PendingNpcInteraction{
                        entity->handle,
                        entity->spawn.mobId,
                        entity->spawn.sourceName,
                        entity->spawn.npcRole,
                        entity->spawn.npcRoleArg0,
                    });
                    const auto menu = BuildNpcMenuOpenFrame(entity->handle);
                    auto encoded = Protocol::EncodeFrame(menu);
                    if (!encoded.ok()) {
                        npcInteraction.Clear();
                        Log("NPC MENUOPEN frame encode failed: " + encoded.error());
                        continue;
                    }
                    Log("SERVER TX opcode=0x201C NC_ACT_NPCMENUOPEN handle=" +
                        std::to_string(entity->handle) + " payload=2");
                    connection->Send(encoded.value());
                } else {
                    npcInteraction.Clear();
                    Log("NPC ROLE direct role=" + entity->spawn.npcRole +
                        " arg0=" + entity->spawn.npcRoleArg0 +
                        " execution deferred; source semantics retained");
                }
                continue;
            }

            if (frame.opcode == kNpcEndOfTrade.wire) {
                npcInteraction.Clear();
                Log("NPC ENDOFTRADE 0x200B; interaction state cleared");
                continue;
            }

            if (frame.opcode == kNpcMenuOpenAck.wire) {
                auto continuation = npcInteraction.ConsumeMenuAck(frame.payload);
                if (!continuation.ok()) {
                    Log("NPC MENU ACK 0x201D rejected: " + continuation.error());
                    continue;
                }

                const auto interaction = std::move(continuation).value();
                Log("NPC MENU ACK 0x201D server_ack=1 handle=" +
                    std::to_string(interaction.handle) +
                    " name=" + interaction.sourceName +
                    " role=" + interaction.role +
                    " arg0=" + interaction.roleArgument);

                if (interaction.role != "Merchant") {
                    Log("NPC ROLE continuation role=" + interaction.role +
                        " arg0=" + interaction.roleArgument +
                        " execution deferred; client dialog contract completed");
                    continue;
                }
                if (!npcCommerce_) {
                    Log("NPC SHOP unavailable for " + interaction.sourceName +
                        ": commerce catalog is not loaded");
                    continue;
                }

                const auto* commerceNpc = npcCommerce_->find(interaction.sourceName);
                auto shop = BuildNpcMerchantMenuFrame(interaction, *npcCommerce_);
                if (!shop.ok()) {
                    Log("NPC SHOP build failed name=" + interaction.sourceName +
                        " roleArg=" + interaction.roleArgument +
                        " error=" + shop.error());
                    continue;
                }
                auto encoded = Protocol::EncodeFrame(shop.value());
                if (!encoded.ok()) {
                    Log("NPC SHOP frame encode failed: " + encoded.error());
                    continue;
                }

                const auto itemCount = commerceNpc ? commerceNpc->entryCount() : 0U;
                const auto tableCount = commerceNpc ? commerceNpc->tables.size() : 0U;
                const auto unresolved = commerceNpc ? commerceNpc->unresolved.size() : 0U;
                std::ostringstream shopTrace;
                shopTrace << "SERVER TX opcode=0x" << std::hex << std::uppercase
                          << static_cast<unsigned>(shop.value().opcode) << ' '
                          << ShopPacketName(interaction.roleArgument)
                          << " handle=" << std::dec << interaction.handle
                          << " name=" << interaction.sourceName
                          << " tables=" << tableCount
                          << " items=" << itemCount
                          << " unresolved=" << unresolved
                          << " payload=" << shop.value().payload.size();
                Log(shopTrace.str());
                connection->Send(encoded.value());
                continue;
            }

            if (frame.opcode == kMapLoginComplete.wire) {
                if (worldPopulationSent) continue;
                if (!worldSpawns_) {
                    Log("WORLD VIS skipped: Hero spawn catalog unavailable");
                    worldPopulationSent = true;
                    continue;
                }
                if (activeMap.empty() || activePlayerHandle == 0U) {
                    Log("WORLD VIS skipped: no completed MAP_LOGIN state");
                    continue;
                }

                const auto spawns = worldSpawns_->spawnsForMap(activeMap);
                Log("WORLD VIS map=" + activeMap +
                    " entities=" + std::to_string(spawns.size()) +
                    " boundary=post-0x1803");
                auto visibility = BuildInitialWorldVisibilityFrames(
                    spawns, activePlayerHandle, 32U);
                if (!visibility.ok()) {
                    Log("WORLD VIS build failed: " + visibility.error());
                    continue;
                }

                bool sendFailed = false;
                std::size_t batchIndex = 0;
                for (const auto& worldFrame : visibility.value().frames) {
                    auto encoded = Protocol::EncodeFrame(worldFrame);
                    if (!encoded.ok()) {
                        Log("WORLD VIS frame encode failed: " + encoded.error());
                        sendFailed = true;
                        break;
                    }
                    const auto batchCount = worldFrame.payload.empty()
                        ? 0U
                        : static_cast<unsigned>(worldFrame.payload.front());
                    Log("SERVER TX opcode=0x1C09 NC_BRIEFINFO_MOB_CMD map=" + activeMap +
                        " batch=" + std::to_string(++batchIndex) +
                        " mobs=" + std::to_string(batchCount) +
                        " payload=" + std::to_string(worldFrame.payload.size()));
                    connection->Send(encoded.value());
                    if (!connection->IsOpen()) {
                        Log("WORLD VIS send failed");
                        sendFailed = true;
                        break;
                    }
                }
                if (!sendFailed) {
                    visibleEntities = visibility.value().entities;
                    worldPopulationSent = true;
                    Log("WORLD VIS complete map=" + activeMap +
                        " entities=" + std::to_string(visibility.value().entityCount) +
                        " batches=" + std::to_string(visibility.value().frames.size()) +
                        " interactive_handles=" + std::to_string(visibleEntities.size()));
                }
                continue;
            }

            if (frame.opcode != kMapLoginRequest.wire) continue;

            auto request = ParseMapLoginRequest(frame.payload);
            if (!request.ok()) {
                Log("MAP_LOGIN_REQ parse error: " + request.error() +
                    "; no MAP_LOGIN_ACK emitted");
                continue;
            }

            Log("MAP_LOGIN_REQ wldmanhandle=" +
                std::to_string(request.value().worldManagerHandle) +
                " charid=" + request.value().characterIdText +
                " checksum_bytes=" +
                std::to_string(request.value().checksum.size()));

            const auto checksumRoot = std::filesystem::path(config_.shnDataRoot);
            auto checksum = ValidateShnFileChecksums(checksumRoot, request.value().checksum);
            if (!checksum.ok()) {
                Log("MAP_LOGIN file check ERROR: " + checksum.error() +
                    "; fail-closed; MAP_LOGIN_ACK not emitted");
                connection->Close();
                break;
            }
            if (checksum.value().mismatch) {
                const auto& mismatch = *checksum.value().mismatch;
                Log("MAP_LOGIN file check MISMATCH index=" +
                    std::to_string(mismatch.index) +
                    " file=" + mismatch.fileName +
                    " client=" + mismatch.expectedClientHash +
                    " server=" + mismatch.serverHash +
                    "; fail-closed; MAP_LOGIN_ACK not emitted");
                connection->Close();
                break;
            }
            Log("MAP_LOGIN file check PASS files=" + std::to_string(kCheckedShnFileCount));

            ZoneCharacterLoginKey login;
            login.worldManagerHandle = request.value().worldManagerHandle;
            login.characterId = request.value().characterId;
            const auto playerHandle = NextPlayerHandle();

            Log("WMS 0x104B NC_CHAR_REGISTNUMBER_REQ player=" +
                std::to_string(playerHandle) +
                " route_reg=4294967295 charid=" + request.value().characterIdText +
                " via persistent retail WMS fanout");
            auto transfer =
                worldManagerBootstrap_->BeginCharacterTransfer(playerHandle, login);
            if (!transfer.ok()) {
                Log("WMS character transfer failed: " + transfer.error() +
                    "; MAP_LOGIN_ACK not emitted");
                connection->Close();
                break;
            }

            const auto& registration = transfer.value().registration;
            const auto& base = transfer.value().state.base;
            const auto& shape = transfer.value().state.shape;
            Log("WMS 0x104C NC_CHAR_REGISTNUMBER_ACK userReg=" +
                std::to_string(registration.userRegistrationNumber) +
                " charReg=" + std::to_string(registration.characterRegistrationNumber));
            Log("WMS 0x101C NC_CHAR_ZONE_CHARDATA_REQ completed player=" +
                std::to_string(playerHandle) +
                " charReg=" + std::to_string(registration.characterRegistrationNumber));
            Log("WMS 0x101F NC_CHAR_ZONE_BASE_CMD charid=" +
                FixedText(base.characterId) +
                " level=" + std::to_string(base.level) +
                " map=" + FixedText(base.currentMap) +
                " x=" + std::to_string(base.x) +
                " y=" + std::to_string(base.y) +
                " dir=" + std::to_string(base.direction));
            Log("WMS 0x1020 NC_CHAR_ZONE_SHAPE_CMD race=" +
                std::to_string(shape.race) +
                " class=" + std::to_string(shape.classId) +
                " gender=" + std::to_string(shape.gender) +
                " hair=" + std::to_string(shape.hairType) +
                " hairColor=" + std::to_string(shape.hairColor) +
                " face=" + std::to_string(shape.faceShape));
            Log("WMS 0x101D NC_CHAR_ZONE_CHARDATA_ACK wldmanhandle=" +
                std::to_string(transfer.value().worldManagerHandle));

            const auto bootstrapFrames = BuildRetailMapLoginBootstrapFrames(base, shape);
            bool bootstrapFailed = false;
            for (const auto& bootstrapFrame : bootstrapFrames) {
                auto encodedBootstrap = Protocol::EncodeFrame(bootstrapFrame);
                if (!encodedBootstrap.ok()) {
                    Log("retail pre-1802 bootstrap frame encode failed: " +
                        encodedBootstrap.error());
                    connection->Close();
                    bootstrapFailed = true;
                    break;
                }

                Log(FormatServerTransmitTrace(bootstrapFrame, encodedBootstrap.value()));
                connection->Send(encodedBootstrap.value());
                if (!connection->IsOpen()) {
                    Log("retail pre-1802 bootstrap send failed");
                    bootstrapFailed = true;
                    break;
                }
            }
            if (bootstrapFailed) break;
            Log("SERVER TX retail pre-1802 bootstrap frames=" +
                std::to_string(bootstrapFrames.size()) + "; next=0x1802");

            const auto worldDataRoot = ResolveWorldDataRoot(config_);
            auto parameter = BuildMapLoginParameterData(worldDataRoot, base, shape);
            if (!parameter.ok()) {
                Log("MAP_LOGIN_ACK parameter build failed: " + parameter.error());
                connection->Close();
                break;
            }

            MapLoginAck ack;
            ack.characterHandle = playerHandle;
            ack.parameterData = parameter.value();
            ack.x = base.x;
            ack.y = base.y;

            auto encodedAck = Protocol::EncodeFrame(
                Protocol::Frame{kMapLoginAck.wire, EncodeMapLoginAck(ack)});
            if (!encodedAck.ok()) {
                Log("MAP_LOGIN_ACK frame encode failed: " + encodedAck.error());
                connection->Close();
                break;
            }

            auto ackFrame = Protocol::DecodeFrame(encodedAck.value());
            if (ackFrame.ok()) Log(FormatServerTransmitTrace(ackFrame.value(), encodedAck.value()));
            connection->Send(encodedAck.value());
            if (!connection->IsOpen()) {
                Log("MAP_LOGIN_ACK send failed");
                break;
            }

            activeMap = FixedText(base.currentMap);
            activePlayerHandle = playerHandle;
            worldPopulationSent = false;
            visibleEntities.clear();
            npcInteraction.Clear();
            Log("SERVER TX 0x1802 NC_MAP_LOGIN_ACK charhandle=" +
                std::to_string(playerHandle) +
                " payload=238 x=" + std::to_string(base.x) +
                " y=" + std::to_string(base.y) +
                "; awaiting client 0x1803 boundary");
        }
    }

    Log("player disconnected");
    connection->Close();
}

void Server::Log(const std::string& message) {
    std::scoped_lock lock(logMutex_);
    std::cerr << "[tw2012-zone] " << message << '\n' << std::flush;
}

}
