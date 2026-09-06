#include "TW2012/Login/WorldManagerS2SSession.h"

#include "Protocol/TW2012/S2SPackets.h"
#include "Protocol/TW2012/S2SUserCount.h"

namespace Shine::TW2012::Login {

Result<Protocol::Frame> WorldManagerS2SSession::OnAccepted() {
    if (readySent_) {
        return Result<Protocol::Frame>::Failure("Login-WM S2S ready already sent");
    }
    readySent_ = true;
    return Result<Protocol::Frame>::Success(Protocol::Frame{
        Protocol::TW2012::kS2SConnectionReady.wire,
        Protocol::TW2012::EncodeS2SConnectionReady(),
    });
}

Result<std::optional<Protocol::Frame>> WorldManagerS2SSession::OnFrame(
    const Protocol::Frame& frame) {
    using namespace Protocol::TW2012;

    if (!readySent_) {
        return Result<std::optional<Protocol::Frame>>::Failure(
            "Login-WM S2S request received before ready");
    }

    if (!authenticated()) {
        if (frame.opcode != kS2SConnectionRequest.wire) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "expected NC_MISC_S2SCONNECTION_REQ from WorldManager");
        }

        auto request = DecodeS2SConnectionRequest(frame.payload, kLoginServerId);
        if (!request.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(request.error());
        }
        if (request.value().serverFromId != kWorldManagerServerId) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "Login 9015 accepts only SERVER_ID_WORLDMANAGER");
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

    if (frame.opcode == kS2SUserCountCommand.wire) {
        auto userCount = DecodeS2SUserCountCommand(frame.payload);
        if (!userCount.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(userCount.error());
        }
        return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
    }

    // Retail-oracle policy: once authenticated, preserve the connection and
    // let the socket layer capture unknown Login<->WM application traffic.
    return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
}

}
