#include "TW2012/WorldManager/Server.h"

#include "Protocol/Ara2016/WorldHandoffPackets.h"
#include "Protocol/BK2006/AvatarPackets.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/Shine2005/LoginPackets.h"
#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/ClientRequestTrace.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/MiscPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "Protocol/TW2012/S2SCaptureTrace.h"
#include "Protocol/TW2012/TW2012InboundFrameStream.h"
#include "Protocol/TW2012/XorCipher.h"
#include "Protocol/TW2012/ZoneS2SPackets.h"
#include "TW2012/WorldManager/AvatarCreateBridge.h"
#include "TW2012/WorldManager/CharacterLoginBridge.h"
#include "TW2012/WorldManager/ClientProfileBridge.h"

#include <array>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <optional>
#include <random>
#include <sstream>
#include <thread>

namespace Shine::TW2012::WorldManager {
namespace {

std::string Hex(ByteView bytes) {
    std::ostringstream out;
    out << std::hex << std::uppercase << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i != 0) out << '-';
        out << std::setw(2) << static_cast<unsigned>(bytes[i]);
    }
    return out.str();
}

std::string CharacterIdText(const std::array<Byte, 16>& id) {
    std::string out;
    for (const auto byte : id) {
        if (byte == 0) break;
        out.push_back(static_cast<char>(byte));
    }
    return out;
}
}

std::uint16_t Server::MakeXorPosition() {
    thread_local std::mt19937 generator(std::random_device{}());
    std::uniform_int_distribution<unsigned> distribution(
        0, static_cast<unsigned>(Protocol::TW2012::XorCipher::kTableSize - 1));
    return static_cast<std::uint16_t>(distribution(generator));
}

std::uint16_t Server::AllocateWorldManagerHandle() {
    for (;;) {
        const auto value = nextWorldManagerHandle_.fetch_add(1);
        const auto handle = static_cast<std::uint16_t>(value & 0xFFFFU);
        if (handle != 0 && handle != 0xFFFFU) return handle;
    }
}

Server::Server(
    const Config& config,
    CharacterServiceClient& characterService)
    : config_(config),
      characterService_(characterService),
      loginControl_(
          config_,
          transfers_,
          [this](const std::string& message) { Log(message); }),
      playerServer_(config_.playerBindAddress, config_.playerPort),
      zoneServiceServer_(config_.zoneServiceBindAddress, config_.zoneServicePort) {}

void Server::Run() {
    std::thread([this]() { loginControl_.Run(); }).detach();
    std::thread([this]() { RunZoneService(); }).detach();
    Log("accepting TW2012 world player connections on " +
        config_.playerBindAddress + ':' + std::to_string(config_.playerPort));
    Log("accepting TW2012 Zone S2S connections on " +
        config_.zoneServiceBindAddress + ':' + std::to_string(config_.zoneServicePort) +
        " service=5");

    for (;;) {
        auto accepted = playerServer_.Accept();
        if (!accepted.ok()) {
            Log("player accept failed: " + accepted.error());
            continue;
        }
        const auto worldManagerHandle = AllocateWorldManagerHandle();
        std::thread([
            this,
            worldManagerHandle,
            connection = std::move(accepted).value()]() mutable {
            ServePlayer(worldManagerHandle, std::move(connection));
        }).detach();
    }
}

void Server::RunZoneService() {
    for (;;) {
        auto accepted = zoneServiceServer_.Accept();
        if (!accepted.ok()) {
            Log("Zone S2S accept failed: " + accepted.error());
            continue;
        }
        const auto connectionId = nextZoneConnectionId_.fetch_add(1);
        Log("WMS-S2S conn=" + std::to_string(connectionId) + " accepted");
        std::thread([this, connectionId, connection = std::move(accepted).value()]() mutable {
            ServeZoneService(connectionId, std::move(connection));
        }).detach();
    }
}

void Server::ServeZoneService(
    std::uint64_t connectionId,
    std::unique_ptr<Net::TcpConnection> connection) {
    using namespace Protocol::TW2012;

    const auto log = [this, connectionId](const std::string& message) {
        Log("WMS-S2S conn=" + std::to_string(connectionId) + ' ' + message);
    };

    const auto sendFrame = [&](const Protocol::Frame& frame) {
        auto encoded = Protocol::EncodeFrame(frame);
        if (!encoded.ok()) {
            log("Zone S2S encode failed: " + encoded.error());
            return false;
        }
        log("Zone S2S TX opcode=0x" + [&]() {
            std::ostringstream out;
            out << std::hex << std::uppercase << std::setw(4) << std::setfill('0')
                << static_cast<unsigned>(frame.opcode);
            return out.str();
        }() + " payload=" + std::to_string(frame.payload.size()) +
            " raw=" + Hex(encoded.value()));
        connection->Send(encoded.value());
        return connection->IsOpen();
    };

    const auto sendServerTime = [&]() {
        const std::time_t now = std::time(nullptr);
        std::tm localTime{};
        if (localtime_s(&localTime, &now) != 0) {
            log("NC_MISC_TIMEFROMWORLD_CMD localtime_s failed");
            return false;
        }
        if (!sendFrame(Protocol::Frame{
                kTimeFromWorld.wire,
                EncodeTimeFromWorld(ToServerTimeFields(localTime))})) {
            return false;
        }
        log("NC_MISC_TIMEFROMWORLD_CMD 0x0821 sent " +
            std::to_string(localTime.tm_hour) + ':' +
            std::to_string(localTime.tm_min) + ':' +
            std::to_string(localTime.tm_sec));
        return true;
    };

    if (!sendFrame(Protocol::Frame{kS2SConnectionReady.wire, EncodeS2SConnectionReady()})) {
        connection->Close();
        return;
    }
    log("Zone S2S RDY sent");

    bool authenticated = false;
    ByteVector pending;
    std::array<Byte, 4096> receiveBuffer{};

    while (connection->IsOpen()) {
        auto received = connection->Receive(receiveBuffer);
        if (!received.ok()) {
            log("Zone S2S receive failed: " + received.error());
            break;
        }
        if (received.value() == 0) break;

        Log(FormatS2SRawChunkTrace(
            "WMS-S2S",
            connectionId,
            ByteView(receiveBuffer.data(), received.value())));

        pending.insert(
            pending.end(),
            receiveBuffer.begin(),
            receiveBuffer.begin() + static_cast<std::ptrdiff_t>(received.value()));

        for (;;) {
            const auto probe = Protocol::ProbeFrame(pending);
            if (probe.status == Protocol::FrameProbeStatus::NeedMore) break;
            if (probe.status == Protocol::FrameProbeStatus::Invalid) {
                log("Zone S2S frame rejected: " + probe.error);
                connection->Close();
                return;
            }
            ByteVector rawFrame(
                pending.begin(),
                pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
            pending.erase(
                pending.begin(),
                pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));

            auto decoded = Protocol::DecodeFrame(rawFrame);
            if (!decoded.ok()) {
                log("Zone S2S decode failed: " + decoded.error());
                connection->Close();
                return;
            }
            const auto& frame = decoded.value();

            Log(FormatS2SFrameTrace("WMS-S2S", connectionId, frame, rawFrame));

            if (!authenticated) {
                if (frame.opcode != kS2SConnectionRequest.wire) {
                    log("Zone S2S expected 0x0802 connection request");
                    connection->Close();
                    return;
                }
                auto request = DecodeS2SConnectionRequest(frame.payload, 5);
                if (!request.ok()) {
                    log("Zone S2S connection request rejected: " + request.error());
                    connection->Close();
                    return;
                }
                if (request.value().serverFromId != 6) {
                    log("Zone S2S rejected non-Zone server id=" +
                        std::to_string(request.value().serverFromId));
                    connection->Close();
                    return;
                }
                if (!sendFrame(Protocol::Frame{
                        kS2SConnectionAck.wire,
                        EncodeS2SConnectionAck(request.value().echoData)})) {
                    connection->Close();
                    return;
                }
                authenticated = true;
                log("Zone S2S authenticated server=6 world=" +
                    std::to_string(request.value().serverFromWorldNum) +
                    " zone=" + std::to_string(request.value().serverFromZoneNum));
                if (!sendServerTime()) {
                    connection->Close();
                    return;
                }
                continue;
            }

            if (frame.opcode == kS2SHeartbeatRequest.wire) {
                if (!frame.payload.empty()) {
                    log("Zone S2S heartbeat request had payload; preserving connection for capture");
                    continue;
                }
                if (!sendFrame(Protocol::Frame{kS2SHeartbeatAck.wire, {}})) {
                    connection->Close();
                    return;
                }
                continue;
            }
            if (frame.opcode == kS2SHeartbeatAck.wire) continue;

            if (frame.opcode == kCharacterRegisterNumberRequest.wire) {
                auto routed = DecodeRoutedZonePayload(frame.payload, kZoneCharacterLoginKeySize);
                if (!routed.ok()) {
                    log("NC_CHAR_REGISTNUMBER_REQ rejected: " + routed.error());
                    continue;
                }
                auto key = DecodeZoneCharacterLoginKey(routed.value().body);
                if (!key.ok()) {
                    log("NC_CHAR_REGISTNUMBER_REQ login key rejected: " + key.error());
                    continue;
                }

                auto registration = zoneTransfers_.Register(
                    key.value().characterId,
                    key.value().worldManagerHandle,
                    routed.value().route.playerHandle);
                if (!registration) {
                    log("NC_CHAR_REGISTNUMBER_REQ no prepared transfer player=" +
                        std::to_string(routed.value().route.playerHandle) +
                        " charid=" + CharacterIdText(key.value().characterId) +
                        " wldmanhandle=" + std::to_string(key.value().worldManagerHandle) +
                        " route_reg=" + std::to_string(routed.value().route.registrationNumber));
                    continue;
                }

                if (!sendServerTime()) {
                    connection->Close();
                    return;
                }

                CharacterRegisterNumberAck ack;
                ack.userRegistrationNumber = registration->userRegistrationNumber;
                ack.characterRegistrationNumber = registration->characterRegistrationNumber;
                ack.login = key.value();
                const auto body = EncodeCharacterRegisterNumberAck(ack);
                const auto response = EncodeRoutedZonePayload(routed.value().route, body);
                if (!sendFrame(Protocol::Frame{kCharacterRegisterNumberAck.wire, response})) {
                    connection->Close();
                    return;
                }
                log("NC_CHAR_REGISTNUMBER_ACK account=" + std::to_string(registration->accountId) +
                    " charNo=" + std::to_string(registration->charNo) +
                    " charid=" + CharacterIdText(registration->characterId) +
                    " wldmanhandle=" + std::to_string(registration->worldManagerHandle) +
                    " userReg=" + std::to_string(registration->userRegistrationNumber) +
                    " charReg=" + std::to_string(registration->characterRegistrationNumber));
                continue;
            }

            if (frame.opcode == kZoneCharacterDataRequest.wire) {
                auto routed = DecodeRoutedZonePayload(frame.payload, kZoneCharacterLoginKeySize);
                if (!routed.ok()) {
                    log("NC_CHAR_ZONE_CHARDATA_REQ rejected: " + routed.error());
                    continue;
                }
                auto key = DecodeZoneCharacterLoginKey(routed.value().body);
                if (!key.ok()) {
                    log("NC_CHAR_ZONE_CHARDATA_REQ login key rejected: " + key.error());
                    continue;
                }
                auto registration = zoneTransfers_.ValidateCharacterDataRequest(
                    routed.value().route.registrationNumber,
                    key.value().characterId,
                    routed.value().route.playerHandle);
                if (!registration ||
                    registration->worldManagerHandle != key.value().worldManagerHandle) {
                    log("NC_CHAR_ZONE_CHARDATA_REQ correlation mismatch player=" +
                        std::to_string(routed.value().route.playerHandle) +
                        " route_reg=" + std::to_string(routed.value().route.registrationNumber) +
                        " charid=" + CharacterIdText(key.value().characterId) +
                        " wldmanhandle=" + std::to_string(key.value().worldManagerHandle));
                    continue;
                }
                log("NC_CHAR_ZONE_CHARDATA_REQ accepted account=" +
                    std::to_string(registration->accountId) +
                    " charNo=" + std::to_string(registration->charNo) +
                    " charid=" + CharacterIdText(registration->characterId) +
                    " wldmanhandle=" + std::to_string(registration->worldManagerHandle) +
                    " charReg=" + std::to_string(registration->characterRegistrationNumber));

                auto state = characterService_.LoadState(
                    registration->worldManagerHandle,
                    registration->charNo);
                if (!state.ok()) {
                    log("NC_CHAR_ZONE_CHARDATA_REQ Character state load failed charNo=" +
                        std::to_string(registration->charNo) + ": " + state.error());
                    continue;
                }
                if (state.value().base.characterId != registration->characterId) {
                    log("NC_CHAR_ZONE_CHARDATA_REQ Character state ID mismatch expected=" +
                        CharacterIdText(registration->characterId) +
                        " got=" + CharacterIdText(state.value().base.characterId));
                    continue;
                }

                auto base = state.value().base;
                base.characterRegistrationNumber = registration->characterRegistrationNumber;
                const ZoneRouteHeader stateRoute{
                    .playerHandle = routed.value().route.playerHandle,
                    .registrationNumber = registration->characterRegistrationNumber,
                };

                const auto baseBody = EncodeCharacterBaseData(base);
                if (!sendFrame(Protocol::Frame{
                        kZoneCharacterBaseCommand.wire,
                        EncodeRoutedZonePayload(stateRoute, baseBody)})) {
                    connection->Close();
                    return;
                }
                log("NC_CHAR_ZONE_BASE_CMD 0x101F sent player=" +
                    std::to_string(stateRoute.playerHandle) +
                    " charReg=" + std::to_string(stateRoute.registrationNumber) +
                    " charid=" + CharacterIdText(base.characterId) +
                    " level=" + std::to_string(base.level));

                const auto shapeBody = EncodeCharacterShapeData(state.value().shape);
                if (!sendFrame(Protocol::Frame{
                        kZoneCharacterShapeCommand.wire,
                        EncodeRoutedZonePayload(stateRoute, shapeBody)})) {
                    connection->Close();
                    return;
                }
                log("NC_CHAR_ZONE_SHAPE_CMD 0x1020 sent player=" +
                    std::to_string(stateRoute.playerHandle) +
                    " charReg=" + std::to_string(stateRoute.registrationNumber) +
                    " race=" + std::to_string(state.value().shape.race) +
                    " class=" + std::to_string(state.value().shape.classId));

                const auto ackBody = EncodeZoneCharacterDataAck(registration->worldManagerHandle);
                if (!sendFrame(Protocol::Frame{
                        kZoneCharacterDataAck.wire,
                        EncodeRoutedZonePayload(stateRoute, ackBody)})) {
                    connection->Close();
                    return;
                }
                log("NC_CHAR_ZONE_CHARDATA_ACK 0x101D sent player=" +
                    std::to_string(stateRoute.playerHandle) +
                    " charReg=" + std::to_string(stateRoute.registrationNumber) +
                    " wldmanhandle=" + std::to_string(registration->worldManagerHandle) +
                    "; retail-correlated state return complete");
                continue;
            }

            log("Zone S2S unknown authenticated opcode preserved for capture opcode=0x" + [&]() {
                std::ostringstream out;
                out << std::hex << std::uppercase << std::setw(4) << std::setfill('0')
                    << static_cast<unsigned>(frame.opcode);
                return out.str();
            }());
        }
    }

    log("Zone S2S peer disconnected");
    connection->Close();
}

void Server::ServePlayer(
    std::uint16_t worldManagerHandle,
    std::unique_ptr<Net::TcpConnection> connection) {
    using namespace Protocol::TW2012;

    const auto xorPosition = MakeXorPosition();
    TW2012InboundFrameStream inbound(xorPosition);
    std::optional<std::uint32_t> authenticatedAccountId;
    ByteVector authenticatedRosterPayload;

    const auto sendFrame = [&](Protocol::Frame frame) {
        auto encoded = Protocol::EncodeFrame(frame);
        if (!encoded.ok()) {
            Log("server frame encode failed: " + encoded.error());
            return false;
        }
        Log(FormatServerTransmitTrace(frame, encoded.value()));
        connection->Send(encoded.value());
        return true;
    };

    auto seedPayload = EncodeSeedPosition(xorPosition);
    if (!seedPayload.ok()) {
        connection->Close();
        return;
    }
    if (!sendFrame(Protocol::Frame{kSeedAck.wire, std::move(seedPayload).value()})) {
        connection->Close();
        return;
    }
    Log("player connected wldmanhandle=" + std::to_string(worldManagerHandle) + "; seed sent");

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

        auto frames = inbound.Push(raw);
        if (!frames.ok()) {
            Log("player protocol receive error: " + frames.error());
            connection->Close();
            break;
        }

        for (const auto& frame : frames.value()) {
            Log(FormatClientRequestTrace(frame));
            Log(FormatClientPayloadTrace(frame, false));

            std::ostringstream opcodeText;
            opcodeText << "player opcode=0x" << std::hex << std::uppercase
                       << static_cast<unsigned>(frame.opcode)
                       << " payload=" << std::dec << frame.payload.size();
            Log(opcodeText.str());

            if (IsLoginWorldRequest(config_.clientProfile, frame.opcode)) {
                std::optional<std::uint32_t> accountId;
                if (config_.clientProfile == ClientProfile::Ara2016) {
                    auto parsed = Protocol::Ara2016::ParseLoginWorldRequest(frame.payload);
                    if (!parsed.ok()) {
                        Log("malformed Ara2016 LOGINWORLD_REQ payload");
                        connection->Close();
                        break;
                    }
                    accountId = transfers_.Consume(parsed.value());
                } else if (config_.clientProfile == ClientProfile::Shine2005) {
                    auto parsed = Protocol::Shine2005::ParseLoginWorldRequest(frame.payload);
                    if (!parsed.ok()) {
                        Log("malformed Shine2005 LOGINWORLD_REQ payload");
                        connection->Close();
                        break;
                    }
                    accountId = transfers_.Consume(parsed.value());
                } else {
                    auto parsed = ParseLoginWorldRequest(frame.payload);
                    if (!parsed.ok()) {
                        Log("malformed LOGINWORLD_REQ payload");
                        connection->Close();
                        break;
                    }
                    accountId = transfers_.Consume(parsed.value());
                }

                if (!accountId) {
                    Log("LOGINWORLD_REQ transfer rejected client_profile=" +
                        std::string(ClientProfileName(config_.clientProfile)));
                    connection->Close();
                    break;
                }

                authenticatedAccountId = *accountId;
                Log("player transfer verified account=" + std::to_string(*accountId) +
                    " wldmanhandle=" + std::to_string(worldManagerHandle) +
                    " client_profile=" + ClientProfileName(config_.clientProfile));

                auto rosterPayload = characterService_.List(
                    worldManagerHandle,
                    *accountId);
                if (!rosterPayload.ok()) {
                    Log("Character S2S roster load failed account=" +
                        std::to_string(*accountId) + ": " + rosterPayload.error());
                    connection->Close();
                    break;
                }

                auto rosterInfo = ValidateAvatarInfoResponse(rosterPayload.value());
                if (!rosterInfo.ok() || rosterInfo.value().backendFailure ||
                    rosterInfo.value().sessionHandle != worldManagerHandle) {
                    Log("Character S2S roster response invalid or WM handle mismatch");
                    connection->Close();
                    break;
                }

                authenticatedRosterPayload = rosterPayload.value();
                auto clientRoster = AdaptRosterForClient(config_.clientProfile, rosterPayload.value());
                if (!clientRoster.ok()) {
                    Log(std::string(ClientProfileName(config_.clientProfile)) +
                        " LOGINWORLD_ACK roster conversion failed: " + clientRoster.error());
                    connection->Close();
                    break;
                }
                ByteVector clientRosterPayload = std::move(clientRoster).value();
                if (config_.clientProfile != ClientProfile::TW2012) {
                    Log(std::string(ClientProfileName(config_.clientProfile)) +
                        " LOGINWORLD_ACK roster converted internal_bytes=" +
                        std::to_string(rosterPayload.value().size()) +
                        " client_bytes=" + std::to_string(clientRosterPayload.size()));
                }

                if (!sendFrame(Protocol::Frame{
                        LoginWorldAckOpcode(config_.clientProfile),
                        std::move(clientRosterPayload)})) {
                    connection->Close();
                    break;
                }
                Log("LOGINWORLD_ACK sent session_handle=" +
                    std::to_string(rosterInfo.value().sessionHandle) +
                    " avatars=" + std::to_string(rosterInfo.value().avatarCount) +
                    " source=CharacterService client_profile=" +
                    ClientProfileName(config_.clientProfile));
                continue;
            }

            if (frame.opcode == kGameTimeRequest.wire) {
                if (!authenticatedAccountId) {
                    Log("GAMETIME_REQ rejected before world authentication");
                    connection->Close();
                    break;
                }
                if (!frame.payload.empty()) {
                    Log("malformed GAMETIME_REQ payload");
                    continue;
                }
                if (config_.suppressGameTimeAck) {
                    Log("GAMETIME_ACK suppressed by M2g diagnostic switch");
                    continue;
                }

                const std::time_t now = std::time(nullptr);
                std::tm localTime{};
                localtime_s(&localTime, &now);
                auto payload = EncodeGameTimeAck(
                    static_cast<std::uint8_t>(localTime.tm_hour),
                    static_cast<std::uint8_t>(localTime.tm_min),
                    static_cast<std::uint8_t>(localTime.tm_sec));
                if (!sendFrame(Protocol::Frame{kGameTimeAck.wire, std::move(payload)})) {
                    connection->Close();
                    break;
                }
                Log("GAMETIME_ACK sent " +
                    std::to_string(localTime.tm_hour) + ':' +
                    std::to_string(localTime.tm_min) + ':' +
                    std::to_string(localTime.tm_sec));
                continue;
            }

            if (frame.opcode == kCharacterLoginRequest.wire) {
                if (!authenticatedAccountId || authenticatedRosterPayload.empty()) {
                    Log("CHAR_LOGIN_REQ rejected before authenticated roster");
                    connection->Close();
                    break;
                }

                auto login = BuildCharacterLoginResponse(
                    authenticatedRosterPayload,
                    frame.payload,
                    config_.zoneHost,
                    config_.zonePort);
                if (!login.ok()) {
                    Log("CHAR_LOGIN_REQ rejected: " + login.error());
                    connection->Close();
                    break;
                }

                const auto slot = login.value().slot;
                const auto selectedCharNo = login.value().charNo;
                const auto selectedCharacterId = login.value().characterId;
                const auto responseOpcode = login.value().response.opcode;
                auto postAckFrames = std::move(login.value().postAckFrames);

                if (selectedCharNo.has_value()) {
                    Log("CHAR_LOGIN_REQ slot=" + std::to_string(slot) +
                        " charNo=" + std::to_string(*selectedCharNo));
                } else {
                    Log("CHAR_LOGIN_REQ slot=" + std::to_string(slot) + " no avatar");
                }

                if (responseOpcode == kCharacterLoginAck.wire &&
                    selectedCharNo.has_value() && selectedCharacterId.has_value()) {
                    if (!zoneTransfers_.Prepare(
                            *authenticatedAccountId,
                            *selectedCharNo,
                            *selectedCharacterId,
                            worldManagerHandle)) {
                        Log("CHAR_LOGIN_REQ failed to prepare Zone transfer");
                        connection->Close();
                        break;
                    }
                    Log("prepared Zone transfer account=" +
                        std::to_string(*authenticatedAccountId) +
                        " charNo=" + std::to_string(*selectedCharNo) +
                        " charid=" + CharacterIdText(*selectedCharacterId) +
                        " wldmanhandle=" + std::to_string(worldManagerHandle));
                }

                auto response = std::move(login.value().response);
                if (!sendFrame(std::move(response))) {
                    connection->Close();
                    break;
                }

                if (responseOpcode == kCharacterLoginAck.wire && selectedCharNo.has_value()) {
                    Log("CHAR_LOGIN_ACK sent slot=" + std::to_string(slot) +
                        " charNo=" + std::to_string(*selectedCharNo) +
                        " zone=" + config_.zoneHost + ':' + std::to_string(config_.zonePort) +
                        " wldmanhandle=" + std::to_string(worldManagerHandle) +
                        " source=cached-roster");

                    bool optionBootstrapOk = true;
                    for (auto& optionFrame : postAckFrames) {
                        const auto optionOpcode = optionFrame.opcode;
                        const auto optionPayloadBytes = optionFrame.payload.size();
                        if (!sendFrame(std::move(optionFrame))) {
                            optionBootstrapOk = false;
                            break;
                        }
                        std::ostringstream optionText;
                        optionText << "CHAR_OPTION bootstrap TX opcode=0x"
                                   << std::hex << std::uppercase << std::setw(4)
                                   << std::setfill('0') << static_cast<unsigned>(optionOpcode)
                                   << " payload=" << std::dec << optionPayloadBytes;
                        Log(optionText.str());
                    }
                    if (!optionBootstrapOk) {
                        connection->Close();
                        break;
                    }
                } else {
                    Log("CHAR_LOGINFAIL_ACK sent slot=" + std::to_string(slot));
                }
                continue;
            }

            if (authenticatedAccountId) {
                auto postHandoff = BuildRetailPostHandoffResponse(frame.opcode, frame.payload);
                if (!postHandoff.ok()) {
                    Log("POST_HANDOFF request rejected: " + postHandoff.error());
                    continue;
                }
                if (postHandoff.value()) {
                    const auto responseOpcode = postHandoff.value()->opcode;
                    const auto responsePayloadBytes = postHandoff.value()->payload.size();
                    if (!sendFrame(std::move(*postHandoff.value()))) {
                        connection->Close();
                        break;
                    }
                    std::ostringstream optionText;
                    optionText << "POST_HANDOFF reply TX request=0x"
                               << std::hex << std::uppercase << std::setw(4)
                               << std::setfill('0') << static_cast<unsigned>(frame.opcode)
                               << " response=0x" << std::setw(4)
                               << static_cast<unsigned>(responseOpcode)
                               << " payload=" << std::dec << responsePayloadBytes;
                    Log(optionText.str());
                    continue;
                }
            }

            if (frame.opcode != kAvatarCreateRequest.wire) continue;
            if (!authenticatedAccountId) {
                Log("AVATAR_CREATE_REQ rejected before world authentication");
                connection->Close();
                break;
            }

            auto request = ParseAvatarCreateRequest(frame.payload);
            if (!request.ok()) {
                Log("AVATAR_CREATE_REQ rejected: " + request.error());
                auto failurePayload = EncodeAvatarCreateFailure(130);
                if (failurePayload.ok()) {
                    sendFrame(Protocol::Frame{
                        kAvatarCreateFailAck.wire, std::move(failurePayload).value()});
                }
                continue;
            }

            const auto& create = request.value();
            Log("avatar create account=" + std::to_string(*authenticatedAccountId) +
                " slot=" + std::to_string(create.slot) +
                " name=" + create.name +
                " race=" + std::to_string(create.race) +
                " class=" + std::to_string(create.classId) +
                " gender=" + std::to_string(create.gender) +
                " hair=" + std::to_string(create.hair) +
                " color=" + std::to_string(create.hairColor) +
                " face=" + std::to_string(create.face));

            auto characterResponse = characterService_.Create(
                worldManagerHandle,
                *authenticatedAccountId,
                config_.worldId,
                0,
                create);
            if (!characterResponse.ok()) {
                Log("Character S2S create failed account=" +
                    std::to_string(*authenticatedAccountId) + ": " +
                    characterResponse.error());
                connection->Close();
                break;
            }

            auto clientResponse = BuildClientAvatarCreateResponse(
                characterResponse.value(),
                worldManagerHandle,
                create.name);
            if (!clientResponse.ok()) {
                Log("Character S2S create response rejected: " + clientResponse.error());
                connection->Close();
                break;
            }

            const auto responseOpcode = clientResponse.value().opcode;
            if (!sendFrame(std::move(clientResponse).value())) {
                connection->Close();
                break;
            }

            if (responseOpcode == kAvatarCreateFailAck.wire) {
                Log("AVATAR_CREATEFAIL_ACK sent source=CharacterService");
            } else {
                Log("AVATAR_CREATESUCC_ACK sent source=CharacterService");
            }
        }
    }

    Log("player disconnected wldmanhandle=" + std::to_string(worldManagerHandle));
    connection->Close();
}

void Server::Log(const std::string& message) {
    std::scoped_lock lock(logMutex_);
    std::cerr << "[tw2012-wm] " << message << '\n' << std::flush;
}

}
