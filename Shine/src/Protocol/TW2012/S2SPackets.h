#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/Opcodes.h"

#include <array>
#include <cstdint>
#include <string>

namespace Shine::Protocol::TW2012 {

inline constexpr OpcodeDef kS2SConnectionReady   = Define(0x0201);
inline constexpr OpcodeDef kS2SConnectionRequest = Define(0x0202);
inline constexpr OpcodeDef kS2SConnectionAck     = Define(0x0203);
inline constexpr OpcodeDef kS2SHeartbeatRequest  = Define(0x0204);
inline constexpr OpcodeDef kS2SHeartbeatAck      = Define(0x0205);
inline constexpr OpcodeDef kUserAvatarListRequest = Define(0x0312);
inline constexpr OpcodeDef kUserAvatarInfoAck     = Define(0x0313);
inline constexpr OpcodeDef kAvatarCreateDataRequest    = Define(0x0502);
inline constexpr OpcodeDef kAvatarCreateDataFailAck    = Define(0x0503);
inline constexpr OpcodeDef kAvatarCreateDataSuccessAck = Define(0x0505);
inline constexpr OpcodeDef kGuildDbAllRequest      = Define(0x1D56);
inline constexpr OpcodeDef kGuildDbAllAck          = Define(0x1D57);
inline constexpr OpcodeDef kGuildDbTokenAllRequest = Define(0x1DBC);
inline constexpr OpcodeDef kGuildDbTokenAllAck     = Define(0x1DBD);
inline constexpr OpcodeDef kGuildTournamentDbGetRequest = Define(0x1D85);
inline constexpr OpcodeDef kGuildTournamentDbGetAck     = Define(0x1D86);
inline constexpr OpcodeDef kGuildTournamentDbSetMatchTimeRequest = Define(0x1D99);
inline constexpr OpcodeDef kGuildTournamentDbSetMatchTimeAck     = Define(0x1D9A);
inline constexpr OpcodeDef kGuildTournamentEnterListDbGetRequest = Define(0x1DF6);
inline constexpr OpcodeDef kGuildTournamentEnterListDbGetAck     = Define(0x1DF7);
inline constexpr OpcodeDef kGuildAcademyStartDbAllRequest = Define(0x2601);
inline constexpr OpcodeDef kGuildAcademyStartDbAllAck     = Define(0x2602);
inline constexpr OpcodeDef kGuildAcademyStartDbGetRankingListRequest = Define(0x2603);
inline constexpr OpcodeDef kGuildAcademyStartDbGetRankingListAck     = Define(0x2604);
inline constexpr OpcodeDef kAuctionExpirationTimeRequest = Define(0x2E02);
inline constexpr OpcodeDef kAuctionExpirationTimeAck     = Define(0x2E03);
inline constexpr OpcodeDef kMidInitCompleteCountCommand = Define(0x300C);

inline constexpr std::size_t kAvatarInformationRecordSize = 125;
inline constexpr std::size_t kMaximumAvatarCount = 5;
inline constexpr std::size_t kGuildTournamentDbGetAckPayloadSize = 204;
inline constexpr std::size_t kGuildTournamentDbSetMatchTimePayloadSize = 42;
inline constexpr std::size_t kGuildTournamentMatchTimeCount = 9;
inline constexpr std::size_t kAuctionExpirationRecordSize = 10;

struct S2SConnectionRequest {
    std::uint8_t echoData{};
    std::uint8_t serverToId{};
    std::uint8_t serverFromId{};
    std::uint8_t serverFromWorldNum{};
    std::uint8_t serverFromZoneNum{};
    std::uint16_t key{};
};

struct GuildTournamentDbSetMatchTimeRequest {
    std::array<std::uint8_t, 6> opaquePrefix{};
    std::array<std::int32_t, kGuildTournamentMatchTimeCount> matchTime{};
};

struct AvatarListRequest {
    std::uint16_t sessionHandle{};
    std::uint32_t accountId{};
};

struct AvatarInfoResponseInfo {
    std::uint16_t sessionHandle{};
    std::uint8_t avatarCount{};
    bool backendFailure{};
};

struct AvatarCreateDataRequest {
    std::uint16_t sessionHandle{};
    std::uint32_t accountId{};
    std::uint8_t createWorld{};
    std::uint8_t adminLevel{};
    AvatarCreateRequest clientData;
};

struct AvatarCreateDataFailure {
    std::uint16_t sessionHandle{};
    std::string name;
    std::uint16_t error{};
};

struct AvatarCreateDataSuccessInfo {
    std::uint16_t sessionHandle{};
    std::uint8_t avatarCount{};
};

[[nodiscard]] ByteVector EncodeS2SConnectionRequest(const S2SConnectionRequest& request);
[[nodiscard]] Result<S2SConnectionRequest> DecodeS2SConnectionRequest(ByteView payload, std::uint8_t expectedServerId);
[[nodiscard]] ByteVector EncodeS2SConnectionReady();
[[nodiscard]] ByteVector EncodeS2SConnectionAck(std::uint8_t echoData);
[[nodiscard]] inline Result<std::uint8_t> DecodeGuildDbAllRequest(ByteView payload) {
    if (payload.size() != 1) {
        return Result<std::uint8_t>::Failure(
            "NC_GUILD_DB_ALL_REQ payload must be exactly 1 byte");
    }
    return Result<std::uint8_t>::Success(payload[0]);
}
[[nodiscard]] inline ByteVector EncodeGuildDbAllEmptySuccess() {
    return ByteVector{0x41, 0x0C, 0x03, 0x00, 0x00};
}
[[nodiscard]] inline Result<std::uint8_t> DecodeGuildDbTokenAllRequest(ByteView payload) {
    if (payload.size() != 1) {
        return Result<std::uint8_t>::Failure(
            "NC_GUILD_DB_TOKEN_ALL_REQ payload must be exactly 1 byte");
    }
    return Result<std::uint8_t>::Success(payload[0]);
}
[[nodiscard]] inline ByteVector EncodeGuildDbTokenAllEmptySuccess() {
    return ByteVector{0x41, 0x0C, 0x03, 0x00, 0x00};
}
[[nodiscard]] inline Result<std::uint32_t> DecodeGuildTournamentDbGetRequest(ByteView payload) {
    if (payload.size() != 4) {
        return Result<std::uint32_t>::Failure(
            "NC_GUILD_TOURNAMENT_DB_GET_REQ payload must be exactly 4 bytes");
    }
    const auto gtNo = static_cast<std::uint32_t>(payload[0]) |
        (static_cast<std::uint32_t>(payload[1]) << 8U) |
        (static_cast<std::uint32_t>(payload[2]) << 16U) |
        (static_cast<std::uint32_t>(payload[3]) << 24U);
    return Result<std::uint32_t>::Success(gtNo);
}
[[nodiscard]] inline ByteVector EncodeGuildTournamentDbGetEmptySuccess() {
    ByteVector payload(kGuildTournamentDbGetAckPayloadSize, 0);
    payload[0] = 0x40;
    payload[1] = 0x0D;
    return payload;
}
[[nodiscard]] inline Result<GuildTournamentDbSetMatchTimeRequest> DecodeGuildTournamentDbSetMatchTimeRequest(
    ByteView payload) {
    if (payload.size() != kGuildTournamentDbSetMatchTimePayloadSize) {
        return Result<GuildTournamentDbSetMatchTimeRequest>::Failure(
            "NC_GUILD_TOURNAMENT_DB_SET_MATCH_TIME_REQ payload must be exactly 42 bytes");
    }

    GuildTournamentDbSetMatchTimeRequest request;
    for (std::size_t i = 0; i < request.opaquePrefix.size(); ++i) {
        request.opaquePrefix[i] = payload[i];
    }
    for (std::size_t i = 0; i < request.matchTime.size(); ++i) {
        const auto offset = 6 + (i * 4);
        const auto value = static_cast<std::uint32_t>(payload[offset]) |
            (static_cast<std::uint32_t>(payload[offset + 1]) << 8U) |
            (static_cast<std::uint32_t>(payload[offset + 2]) << 16U) |
            (static_cast<std::uint32_t>(payload[offset + 3]) << 24U);
        request.matchTime[i] = static_cast<std::int32_t>(value);
    }
    return Result<GuildTournamentDbSetMatchTimeRequest>::Success(request);
}
[[nodiscard]] inline ByteVector EncodeGuildTournamentDbSetMatchTimeSuccess(
    const GuildTournamentDbSetMatchTimeRequest& request) {
    return ByteVector{
        0x40, 0x0D,
        request.opaquePrefix[2], request.opaquePrefix[3],
        request.opaquePrefix[4], request.opaquePrefix[5]};
}
[[nodiscard]] inline Result<std::uint32_t> DecodeGuildTournamentEnterListDbGetRequest(ByteView payload) {
    if (payload.size() != 4) {
        return Result<std::uint32_t>::Failure(
            "NC_GUILD_TOURNAMENT_ENTER_LIST_DB_GET_REQ payload must be exactly 4 bytes");
    }
    const auto gtNo = static_cast<std::uint32_t>(payload[0]) |
        (static_cast<std::uint32_t>(payload[1]) << 8U) |
        (static_cast<std::uint32_t>(payload[2]) << 16U) |
        (static_cast<std::uint32_t>(payload[3]) << 24U);
    return Result<std::uint32_t>::Success(gtNo);
}
[[nodiscard]] inline ByteVector EncodeGuildTournamentEnterListDbGetEmptySuccess() {
    return ByteVector{0x50, 0x0D, 0x03, 0x00, 0x00};
}
[[nodiscard]] inline Result<std::uint8_t> DecodeGuildAcademyStartDbAllRequest(ByteView payload) {
    if (payload.size() != 1) {
        return Result<std::uint8_t>::Failure(
            "NC_GUILD_ACADEMY_START_DB_ALL_REQ payload must be exactly 1 byte");
    }
    return Result<std::uint8_t>::Success(payload[0]);
}
[[nodiscard]] inline ByteVector EncodeGuildAcademyStartDbAllEmptySuccess() {
    return ByteVector{0x80, 0x17, 0x03, 0x00, 0x00};
}
[[nodiscard]] inline Result<std::uint32_t> DecodeGuildAcademyStartDbGetRankingListRequest(ByteView payload) {
    if (payload.size() != 4) {
        return Result<std::uint32_t>::Failure(
            "NC_GUILD_ACADEMY_START_DB_GET_RANKING_LIST_REQ payload must be exactly 4 bytes");
    }
    const auto roundTime = static_cast<std::uint32_t>(payload[0]) |
        (static_cast<std::uint32_t>(payload[1]) << 8U) |
        (static_cast<std::uint32_t>(payload[2]) << 16U) |
        (static_cast<std::uint32_t>(payload[3]) << 24U);
    return Result<std::uint32_t>::Success(roundTime);
}
[[nodiscard]] inline ByteVector EncodeGuildAcademyStartDbGetRankingListEmptySuccess() {
    return ByteVector{
        0xB8, 0x18, 0x03,
        0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00};
}
[[nodiscard]] inline Result<std::uint16_t> DecodeAuctionExpirationTimeRequest(ByteView payload) {
    if (payload.size() != 2) {
        return Result<std::uint16_t>::Failure(
            "NC_AUCTION_EXPIRATION_TIME_REQ payload must be exactly 2 bytes");
    }
    const auto expirationTime = static_cast<std::uint16_t>(payload[0]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(payload[1]) << 8U);
    return Result<std::uint16_t>::Success(expirationTime);
}
[[nodiscard]] inline ByteVector EncodeAuctionExpirationTimeEmptyAck() {
    return ByteVector{0x00, 0x00};
}
[[nodiscard]] inline Result<std::uint8_t> DecodeMidInitCompleteCountCommand(ByteView payload) {
    if (payload.size() != 1) {
        return Result<std::uint8_t>::Failure(
            "NC_MID_INIT_COMPLETE_CNT_CMD payload must be exactly 1 byte");
    }
    return Result<std::uint8_t>::Success(payload[0]);
}

[[nodiscard]] ByteVector EncodeAvatarListRequest(const AvatarListRequest& request);
[[nodiscard]] Result<AvatarListRequest> DecodeAvatarListRequest(ByteView payload);
[[nodiscard]] ByteVector EncodeAvatarInfoFailure(std::uint16_t sessionHandle);
[[nodiscard]] Result<AvatarInfoResponseInfo> ValidateAvatarInfoResponse(ByteView payload);

[[nodiscard]] Result<ByteVector> EncodeAvatarCreateDataRequest(const AvatarCreateDataRequest& request);
[[nodiscard]] Result<AvatarCreateDataRequest> DecodeAvatarCreateDataRequest(ByteView payload);
[[nodiscard]] Result<ByteVector> EncodeAvatarCreateDataFailure(
    std::uint16_t sessionHandle,
    const std::string& name,
    std::uint16_t error);
[[nodiscard]] Result<AvatarCreateDataFailure> DecodeAvatarCreateDataFailure(ByteView payload);
[[nodiscard]] Result<ByteVector> EncodeAvatarCreateDataSuccess(
    std::uint16_t sessionHandle,
    const AvatarInformation& avatar);
[[nodiscard]] Result<AvatarCreateDataSuccessInfo> ValidateAvatarCreateDataSuccess(ByteView payload);
[[nodiscard]] std::uint16_t CharacterCreateDatabaseError(std::int32_t result) noexcept;

}
