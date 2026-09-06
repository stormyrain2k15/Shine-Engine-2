#include "TW2012/GameLogService/S2SSession.h"

#include "Protocol/TW2012/S2SPackets.h"

namespace Shine::TW2012::GameLogService {

S2SSession::S2SSession(std::uint8_t localServerId) noexcept
    : localServerId_(localServerId) {}

Result<Protocol::Frame> S2SSession::OnAccepted() {
    if (readySent_) {
        return Result<Protocol::Frame>::Failure("S2S ready already sent");
    }
    readySent_ = true;
    return Result<Protocol::Frame>::Success(Protocol::Frame{
        Protocol::TW2012::kS2SConnectionReady.wire,
        Protocol::TW2012::EncodeS2SConnectionReady(),
    });
}

Result<std::optional<Protocol::Frame>> S2SSession::OnFrame(const Protocol::Frame& frame) {
    using namespace Protocol::TW2012;

    if (!readySent_) {
        return Result<std::optional<Protocol::Frame>>::Failure(
            "S2S request received before ready");
    }

    if (!authenticated()) {
        if (frame.opcode != kS2SConnectionRequest.wire) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "expected NC_MISC_S2SCONNECTION_REQ");
        }

        auto request = DecodeS2SConnectionRequest(frame.payload, localServerId_);
        if (!request.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(request.error());
        }

        remote_ = RemoteIdentity{
            .serverId = request.value().serverFromId,
            .worldId = request.value().serverFromWorldNum,
            .zoneId = request.value().serverFromZoneNum,
        };

        return Result<std::optional<Protocol::Frame>>::Success(Protocol::Frame{
            kS2SConnectionAck.wire,
            EncodeS2SConnectionAck(request.value().echoData),
        });
    }

    if (frame.opcode == kS2SHeartbeatRequest.wire) {
        if (!frame.payload.empty()) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "NC_MISC_HEARTBEAT_REQ payload must be empty");
        }
        return Result<std::optional<Protocol::Frame>>::Success(Protocol::Frame{
            kS2SHeartbeatAck.wire,
            {},
        });
    }

    if (frame.opcode == kS2SHeartbeatAck.wire) {
        if (!frame.payload.empty()) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "NC_MISC_HEARTBEAT_ACK payload must be empty");
        }
        return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
    }

    // Capture-oracle policy: do not invent GameLog responses. Keep the peer
    // connected and let Server log the exact authenticated traffic so the next
    // required contract is established by the retail service itself.
    return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
}

}
