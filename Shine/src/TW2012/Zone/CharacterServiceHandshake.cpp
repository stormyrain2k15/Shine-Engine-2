#include "TW2012/Zone/CharacterServiceHandshake.h"

#include "Protocol/TW2012/S2SPackets.h"

namespace Shine::TW2012::Zone {

CharacterServiceHandshake::CharacterServiceHandshake(
    std::uint8_t worldId,
    std::uint8_t zoneId) noexcept
    : worldId_(worldId), zoneId_(zoneId) {}

bool CharacterServiceHandshake::ready() const noexcept {
    return state_ == State::Ready;
}

Result<std::optional<Protocol::Frame>> CharacterServiceHandshake::OnFrame(
    const Protocol::Frame& frame) {
    using namespace Protocol::TW2012;

    if (state_ == State::Ready) {
        if (frame.opcode == kS2SHeartbeatRequest.wire) {
            if (!frame.payload.empty()) {
                return Result<std::optional<Protocol::Frame>>::Failure(
                    "NC_MISC_HEARTBEAT_REQ payload must be empty");
            }
            return Result<std::optional<Protocol::Frame>>::Success(
                Protocol::Frame{kS2SHeartbeatAck.wire, {}});
        }
        if (frame.opcode == kS2SHeartbeatAck.wire) {
            if (!frame.payload.empty()) {
                return Result<std::optional<Protocol::Frame>>::Failure(
                    "NC_MISC_HEARTBEAT_ACK payload must be empty");
            }
            return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
        }
        return Result<std::optional<Protocol::Frame>>::Failure(
            "unexpected Character S2S opcode after Zone handshake");
    }

    if (state_ == State::AwaitReady) {
        if (frame.opcode != kS2SConnectionReady.wire) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "expected NC_MISC_S2SCONNECTION_RDY");
        }
        if (!frame.payload.empty()) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "NC_MISC_S2SCONNECTION_RDY payload must be empty");
        }

        S2SConnectionRequest request{
            .echoData = 0,
            .serverToId = 2,
            .serverFromId = 6,
            .serverFromWorldNum = worldId_,
            .serverFromZoneNum = zoneId_,
        };
        state_ = State::AwaitAck;
        return Result<std::optional<Protocol::Frame>>::Success(
            Protocol::Frame{kS2SConnectionRequest.wire,
                            EncodeS2SConnectionRequest(request)});
    }

    if (frame.opcode != kS2SConnectionAck.wire) {
        return Result<std::optional<Protocol::Frame>>::Failure(
            "expected NC_MISC_S2SCONNECTION_ACK");
    }
    if (frame.payload != ByteVector({0x00U, 0x00U, 0x00U})) {
        return Result<std::optional<Protocol::Frame>>::Failure(
            "malformed NC_MISC_S2SCONNECTION_ACK payload");
    }

    state_ = State::Ready;
    return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
}

}
