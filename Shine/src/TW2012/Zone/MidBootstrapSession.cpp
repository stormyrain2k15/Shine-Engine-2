#include "TW2012/Zone/MidBootstrapSession.h"

#include "Protocol/TW2012/MiscPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "Protocol/TW2012/ZonePackets.h"
#include "TW2012/Zone/ServerTimeState.h"

#include <utility>

namespace Shine::TW2012::Zone {

MidBootstrapSession::MidBootstrapSession(
    std::uint8_t worldId,
    std::uint8_t zoneId,
    std::vector<Protocol::TW2012::MidMapInfo> localMaps)
    : worldId_(worldId),
      zoneId_(zoneId),
      localMaps_(std::move(localMaps)) {}

Result<Protocol::Frame> MidBootstrapSession::OnReady(const Protocol::Frame& ready) {
    using namespace Protocol::TW2012;
    if (readySeen_) {
        return Result<Protocol::Frame>::Failure("TW2012 MID WMS RDY received twice");
    }
    if (ready.opcode != kS2SConnectionReady.wire || !ready.payload.empty()) {
        return Result<Protocol::Frame>::Failure("TW2012 MID WMS expected empty 0x0801 RDY");
    }

    readySeen_ = true;
    S2SConnectionRequest request;
    request.echoData = 0;
    request.serverToId = 5;
    request.serverFromId = 6;
    request.serverFromWorldNum = worldId_;
    request.serverFromZoneNum = zoneId_;
    request.key = 11;
    return Result<Protocol::Frame>::Success(Protocol::Frame{
        kS2SConnectionRequest.wire,
        EncodeS2SConnectionRequest(request)});
}

Result<std::optional<Protocol::Frame>> MidBootstrapSession::OnFrame(const Protocol::Frame& frame) {
    using namespace Protocol::TW2012;
    if (!readySeen_) {
        return Result<std::optional<Protocol::Frame>>::Failure(
            "TW2012 MID WMS frame received before 0x0801 RDY");
    }

    if (!authenticated_) {
        if (frame.opcode != kS2SConnectionAck.wire ||
            frame.payload != EncodeS2SConnectionAck(0)) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "TW2012 MID WMS expected 0x0803 ACK");
        }
        authenticated_ = true;
        return Result<std::optional<Protocol::Frame>>::Success(
            BuildRetailZoneMapRegistrationFrame());
    }

    if (frame.opcode == kS2SHeartbeatRequest.wire) {
        if (!frame.payload.empty()) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "TW2012 MID WMS heartbeat request had payload");
        }
        return Result<std::optional<Protocol::Frame>>::Success(
            Protocol::Frame{kS2SHeartbeatAck.wire, {}});
    }
    if (frame.opcode == kS2SHeartbeatAck.wire) {
        if (!frame.payload.empty()) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "TW2012 MID WMS heartbeat ACK had payload");
        }
        return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
    }

    if (frame.opcode == kTimeFromWorld.wire) {
        auto decoded = DecodeTimeFromWorld(frame.payload);
        if (!decoded.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "TW2012 MID WMS server-time packet rejected: " + decoded.error());
        }
        ServerTimeState::Instance().Update(decoded.value());
        return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
    }

    if (frame.opcode == kMidGetMapInfoRequest.wire) {
        auto request = DecodeMidGetMapInfoRequest(frame.payload);
        if (!request.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(request.error());
        }

        std::vector<MidMapInfo> matching;
        for (const auto& requested : request.value().mapNames) {
            for (const auto& local : localMaps_) {
                if (local.mapName == requested) {
                    matching.push_back(local);
                    break;
                }
            }
        }

        auto payload = EncodeMidGetMapInfoAck(matching);
        if (!payload.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(payload.error());
        }
        return Result<std::optional<Protocol::Frame>>::Success(
            Protocol::Frame{kMidGetMapInfoAck.wire, std::move(payload).value()});
    }

    // Preserve the authenticated control socket when retail WM advances to another
    // command. Unknown commands are observed by the network wrapper; no response is guessed.
    return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
}

}
