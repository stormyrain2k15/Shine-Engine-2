#include "TW2012/CharacterService/S2SSession.h"

#include "Protocol/TW2012/S2SPackets.h"

namespace Shine::TW2012::CharacterService {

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

    if (remote_.has_value() && remote_->serverId == 5 &&
        frame.opcode == kGuildTournamentEnterListDbGetRequest.wire) {
        auto gtNo = DecodeGuildTournamentEnterListDbGetRequest(frame.payload);
        if (!gtNo.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(gtNo.error());
        }
        return Result<std::optional<Protocol::Frame>>::Success(Protocol::Frame{
            kGuildTournamentEnterListDbGetAck.wire,
            EncodeGuildTournamentEnterListDbGetEmptySuccess(),
        });
    }

    if (remote_.has_value() && remote_->serverId == 5 &&
        frame.opcode == kGuildTournamentDbSetMatchTimeRequest.wire) {
        auto request = DecodeGuildTournamentDbSetMatchTimeRequest(frame.payload);
        if (!request.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(request.error());
        }
        return Result<std::optional<Protocol::Frame>>::Success(Protocol::Frame{
            kGuildTournamentDbSetMatchTimeAck.wire,
            EncodeGuildTournamentDbSetMatchTimeSuccess(request.value()),
        });
    }

    if (remote_.has_value() && remote_->serverId == 5 &&
        frame.opcode == kGuildAcademyStartDbAllRequest.wire) {
        auto opaque = DecodeGuildAcademyStartDbAllRequest(frame.payload);
        if (!opaque.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(opaque.error());
        }
        return Result<std::optional<Protocol::Frame>>::Success(Protocol::Frame{
            kGuildAcademyStartDbAllAck.wire,
            EncodeGuildAcademyStartDbAllEmptySuccess(),
        });
    }

    if (remote_.has_value() && remote_->serverId == 5 &&
        frame.opcode == kGuildAcademyStartDbGetRankingListRequest.wire) {
        auto roundTime = DecodeGuildAcademyStartDbGetRankingListRequest(frame.payload);
        if (!roundTime.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(roundTime.error());
        }
        return Result<std::optional<Protocol::Frame>>::Success(Protocol::Frame{
            kGuildAcademyStartDbGetRankingListAck.wire,
            EncodeGuildAcademyStartDbGetRankingListEmptySuccess(),
        });
    }

    if (remote_.has_value() && remote_->serverId == 5 &&
        frame.opcode == kAuctionExpirationTimeRequest.wire) {
        auto expirationTime = DecodeAuctionExpirationTimeRequest(frame.payload);
        if (!expirationTime.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(expirationTime.error());
        }
        return Result<std::optional<Protocol::Frame>>::Success(Protocol::Frame{
            kAuctionExpirationTimeAck.wire,
            EncodeAuctionExpirationTimeEmptyAck(),
        });
    }

    if (remote_.has_value() && remote_->serverId == 5 &&
        frame.opcode == kMidInitCompleteCountCommand.wire) {
        auto opaque = DecodeMidInitCompleteCountCommand(frame.payload);
        if (!opaque.ok()) {
            return Result<std::optional<Protocol::Frame>>::Failure(opaque.error());
        }
        return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
    }

    return Result<std::optional<Protocol::Frame>>::Failure(
        "unexpected S2S opcode after authentication");
}

}
