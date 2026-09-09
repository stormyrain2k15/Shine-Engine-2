#include "TW2012/Zone/Server.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/ClientRequestTrace.h"
#include "Protocol/TW2012/ItemDbPackets.h"
#include "Protocol/TW2012/NpcMenuPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/XorCipher.h"
#include "Protocol/TW2012/ZonePackets.h"
#include "Protocol/TW2012/ZoneS2SPackets.h"
#include "TW2012/Zone/MapLoginParameterData.h"
#include "TW2012/Zone/MidMapCatalog.h"
#include "TW2012/Zone/NpcInteractionState.h"
#include "TW2012/Zone/NpcMerchantMenu.h"
#include "TW2012/Zone/PlayerInventoryState.h"
#include "TW2012/Zone/PlayerItemTransactions.h"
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
      characterService_(std::make_unique<CharacterServiceClient>(config_)),
      playerServer_(config_.playerBindAddress, config_.playerPort) {}

void Server::Run() {
    Log("accepting TW2012 zone player connections on " +
        config_.playerBindAddress + ':' + std::to_string(config_.playerPort));
    Log("WMS target=" + config_.worldManagerHost + ':' +
        std::to_string(config_.worldManagerPort) + " identity=6->5 world=" +
        std::to_string(config_.worldId) + " zone=" + std::to_string(config_.zoneId));
    Log("Character target=" + config_.characterHost + ':' +
        std::to_string(config_.characterPort) + " identity=6->2 key=8");
    Log("SHN file check root=" + std::filesystem::absolute(config_.shnDataRoot).string() +
        " files=" + std::to_string(kCheckedShnFileCount));

    const auto worldDataRoot = ResolveWorldDataRoot(config_);
    Log("World parameter root=" + std::filesystem::absolute(worldDataRoot).string());

    auto zoneContent = Data::ZoneContentCatalog::Load(
        std::filesystem::path(config_.shnDataRoot),
        worldDataRoot / "Field.txt",
        "Fiesta",
        config_.zoneId);
    if (!zoneContent.ok()) {
        Log("Zone content catalog unavailable: " + zoneContent.error() +
            "; world visibility/shops disabled; proven login path remains active");
    } else {
        zoneContent_ = std::make_unique<Data::ZoneContentCatalog>(
            std::move(zoneContent).value());
        Log("Zone content catalog loaded zone=" + std::to_string(config_.zoneId) +
            " maps=" + std::to_string(zoneContent_->mapCount()) +
            " populated_maps=" + std::to_string(zoneContent_->populatedMapCount()) +
            " entities=" + std::to_string(zoneContent_->spawnCount()) +
            " merchants=" + std::to_string(zoneContent_->commerceNpcCount()) +
            " link_args=" + std::to_string(zoneContent_->linkArgumentCount()) +
            " links=" + std::to_string(zoneContent_->linkCount()) +
