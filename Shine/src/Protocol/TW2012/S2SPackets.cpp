#include "Protocol/TW2012/S2SPackets.h"

#include <algorithm>

namespace Shine::Protocol::TW2012 {
namespace {
void AppendU16(ByteVector& out, std::uint16_t value) {
    out.push_back(static_cast<Byte>(value & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
}

void AppendU32(ByteVector& out, std::uint32_t value) {
    out.push_back(static_cast<Byte>(value & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 24U) & 0xFFU));
}

std::uint16_t ReadU16(ByteView input, std::size_t offset) {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(input[offset]) |
        (static_cast<std::uint16_t>(input[offset + 1]) << 8U));
}

std::uint32_t ReadU32(ByteView input, std::size_t offset) {
    return static_cast<std::uint32_t>(input[offset]) |
           (static_cast<std::uint32_t>(input[offset + 1]) << 8U) |
           (static_cast<std::uint32_t>(input[offset + 2]) << 16U) |
           (static_cast<std::uint32_t>(input[offset + 3]) << 24U);
}

Result<ByteVector> EncodeClientCreateData(const AvatarCreateRequest& request) {
    if (request.slot > 5) return Result<ByteVector>::Failure("TW2012 avatar slot is outside 0..5");
    if (request.name.empty() || request.name.size() > 16) {
        return Result<ByteVector>::Failure("TW2012 avatar create name must be 1..16 bytes");
    }
    if (!IsKnownRace(request.race) || !IsCreateClass(request.classId) || request.gender > 1 ||
        !IsKnownHair(request.hair) || !IsKnownHairColor(request.hairColor) || !IsKnownFace(request.face)) {
        return Result<ByteVector>::Failure("TW2012 avatar create appearance contains unsupported values");
    }

    ByteVector out;
    out.reserve(21);
    out.push_back(request.slot);
    for (const unsigned char ch : request.name) out.push_back(static_cast<Byte>(ch));
    out.insert(out.end(), 16 - request.name.size(), 0);
    out.push_back(static_cast<Byte>(
        (request.race & 0x03U) |
        ((request.classId & 0x1FU) << 2U) |
        ((request.gender & 0x01U) << 7U)));
    out.push_back(request.hair);
    out.push_back(request.hairColor);
    out.push_back(request.face);
    return Result<ByteVector>::Success(std::move(out));
}
}

ByteVector EncodeS2SConnectionRequest(const S2SConnectionRequest& request) {
    const auto key = static_cast<std::uint16_t>(request.serverToId + request.serverFromId);
    return ByteVector{
        request.echoData,
        request.serverToId,
        request.serverFromId,
        request.serverFromWorldNum,
        request.serverFromZoneNum,
        static_cast<Byte>(key & 0x00FFU),
        static_cast<Byte>((key >> 8U) & 0x00FFU),
    };
}

Result<S2SConnectionRequest> DecodeS2SConnectionRequest(ByteView payload, std::uint8_t expectedServerId) {
    if (payload.size() != 7) {
        return Result<S2SConnectionRequest>::Failure("S2S connection request payload must be 7 bytes");
    }

    const auto key = ReadU16(payload, 5);

    if (payload[1] != expectedServerId) {
        return Result<S2SConnectionRequest>::Failure("S2S connection request target server id mismatch");
    }

    const auto expectedKey = static_cast<std::uint16_t>(payload[1] + payload[2]);
    if (key != expectedKey) {
        return Result<S2SConnectionRequest>::Failure("S2S connection request key mismatch");
    }

    return Result<S2SConnectionRequest>::Success(S2SConnectionRequest{
        .echoData = payload[0],
        .serverToId = payload[1],
        .serverFromId = payload[2],
        .serverFromWorldNum = payload[3],
        .serverFromZoneNum = payload[4],
        .key = key,
    });
}

ByteVector EncodeS2SConnectionReady() {
    return {};
}

ByteVector EncodeS2SConnectionAck(std::uint8_t echoData) {
    return ByteVector{echoData, 0x00, 0x00};
}

ByteVector EncodeAvatarListRequest(const AvatarListRequest& request) {
    ByteVector out;
    out.reserve(6);
    AppendU16(out, request.sessionHandle);
    AppendU32(out, request.accountId);
    return out;
}

Result<AvatarListRequest> DecodeAvatarListRequest(ByteView payload) {
    if (payload.size() != 6) {
        return Result<AvatarListRequest>::Failure(
            "NC_USER_AVATAR_LIST_REQ payload must be exactly 6 bytes");
    }

    return Result<AvatarListRequest>::Success(AvatarListRequest{
        .sessionHandle = ReadU16(payload, 0),
        .accountId = ReadU32(payload, 2),
    });
}

ByteVector EncodeAvatarInfoFailure(std::uint16_t sessionHandle) {
    ByteVector out;
    out.reserve(3);
    AppendU16(out, sessionHandle);
    out.push_back(0xFF);
    return out;
}

Result<AvatarInfoResponseInfo> ValidateAvatarInfoResponse(ByteView payload) {
    if (payload.size() < 3) {
        return Result<AvatarInfoResponseInfo>::Failure(
            "NC_USER_AVATARINFO_ACK payload is shorter than its 3-byte header");
    }

    const auto sessionHandle = ReadU16(payload, 0);
    const auto count = payload[2];
    if (count == 0xFF) {
        if (payload.size() != 3) {
            return Result<AvatarInfoResponseInfo>::Failure(
                "NC_USER_AVATARINFO_ACK failure payload must be exactly 3 bytes");
        }
        return Result<AvatarInfoResponseInfo>::Success(AvatarInfoResponseInfo{
            .sessionHandle = sessionHandle,
            .avatarCount = count,
            .backendFailure = true,
        });
    }

    if (count > kMaximumAvatarCount) {
        return Result<AvatarInfoResponseInfo>::Failure(
            "NC_USER_AVATARINFO_ACK avatar count exceeds the TW2012 five-avatar limit");
    }

    const auto expectedSize =
        static_cast<std::size_t>(3) +
        static_cast<std::size_t>(count) * kAvatarInformationRecordSize;
    if (payload.size() != expectedSize) {
        return Result<AvatarInfoResponseInfo>::Failure(
            "NC_USER_AVATARINFO_ACK payload size does not match avatar count");
    }

    return Result<AvatarInfoResponseInfo>::Success(AvatarInfoResponseInfo{
        .sessionHandle = sessionHandle,
        .avatarCount = count,
        .backendFailure = false,
    });
}

Result<ByteVector> EncodeAvatarCreateDataRequest(const AvatarCreateDataRequest& request) {
    if (request.accountId == 0) {
        return Result<ByteVector>::Failure("NC_AVATAR_CREATEDATA_REQ account id must be nonzero");
    }
    auto clientData = EncodeClientCreateData(request.clientData);
    if (!clientData.ok()) return Result<ByteVector>::Failure(clientData.error());

    ByteVector out;
    out.reserve(29);
    AppendU16(out, request.sessionHandle);
    AppendU32(out, request.accountId);
    out.push_back(request.createWorld);
    out.push_back(request.adminLevel);
    auto encodedClientData = std::move(clientData).value();
    out.insert(out.end(), encodedClientData.begin(), encodedClientData.end());
    return Result<ByteVector>::Success(std::move(out));
}

Result<AvatarCreateDataRequest> DecodeAvatarCreateDataRequest(ByteView payload) {
    if (payload.size() != 29) {
        return Result<AvatarCreateDataRequest>::Failure(
            "NC_AVATAR_CREATEDATA_REQ payload must be exactly 29 bytes");
    }
    const auto accountId = ReadU32(payload, 2);
    if (accountId == 0) {
        return Result<AvatarCreateDataRequest>::Failure("NC_AVATAR_CREATEDATA_REQ account id is zero");
    }
    const ByteView clientData(payload.data() + 8, 21);
    auto parsed = ParseAvatarCreateRequest(clientData);
    if (!parsed.ok()) return Result<AvatarCreateDataRequest>::Failure(parsed.error());

    return Result<AvatarCreateDataRequest>::Success(AvatarCreateDataRequest{
        .sessionHandle = ReadU16(payload, 0),
        .accountId = accountId,
        .createWorld = payload[6],
        .adminLevel = payload[7],
        .clientData = std::move(parsed).value(),
    });
}

Result<ByteVector> EncodeAvatarCreateDataFailure(
    std::uint16_t sessionHandle,
    const std::string& name,
    std::uint16_t error) {
    if (name.empty() || name.size() > 16) {
        return Result<ByteVector>::Failure("NC_AVATAR_CREATEDATAFAIL_ACK name must be 1..16 bytes");
    }
    ByteVector out;
    out.reserve(20);
    AppendU16(out, sessionHandle);
    for (const unsigned char ch : name) out.push_back(static_cast<Byte>(ch));
    out.insert(out.end(), 16 - name.size(), 0);
    AppendU16(out, error);
    return Result<ByteVector>::Success(std::move(out));
}

Result<AvatarCreateDataFailure> DecodeAvatarCreateDataFailure(ByteView payload) {
    if (payload.size() != 20) {
        return Result<AvatarCreateDataFailure>::Failure(
            "NC_AVATAR_CREATEDATAFAIL_ACK payload must be exactly 20 bytes");
    }
    const auto nameBegin = payload.begin() + 2;
    const auto nameEnd = nameBegin + 16;
    const auto nul = std::find(nameBegin, nameEnd, static_cast<Byte>(0));
    std::string name(nameBegin, nul);
    if (name.empty()) {
        return Result<AvatarCreateDataFailure>::Failure("NC_AVATAR_CREATEDATAFAIL_ACK name is empty");
    }
    return Result<AvatarCreateDataFailure>::Success(AvatarCreateDataFailure{
        .sessionHandle = ReadU16(payload, 0),
        .name = std::move(name),
        .error = ReadU16(payload, 18),
    });
}

Result<ByteVector> EncodeAvatarCreateDataSuccess(
    std::uint16_t sessionHandle,
    const AvatarInformation& avatar) {
    auto clientPayload = EncodeAvatarCreateSuccess(avatar);
    if (!clientPayload.ok()) return Result<ByteVector>::Failure(clientPayload.error());
    ByteVector out;
    out.reserve(128);
    AppendU16(out, sessionHandle);
    auto encodedAvatar = std::move(clientPayload).value();
    out.insert(out.end(), encodedAvatar.begin(), encodedAvatar.end());
    if (out.size() != 128) {
        return Result<ByteVector>::Failure("NC_AVATAR_CREATEDATASUC_ACK internal size mismatch");
    }
    return Result<ByteVector>::Success(std::move(out));
}

Result<AvatarCreateDataSuccessInfo> ValidateAvatarCreateDataSuccess(ByteView payload) {
    if (payload.size() != 128) {
        return Result<AvatarCreateDataSuccessInfo>::Failure(
            "NC_AVATAR_CREATEDATASUC_ACK payload must be exactly 128 bytes");
    }
    if (payload[2] != 1) {
        return Result<AvatarCreateDataSuccessInfo>::Failure(
            "NC_AVATAR_CREATEDATASUC_ACK must contain exactly one avatar");
    }
    return Result<AvatarCreateDataSuccessInfo>::Success(AvatarCreateDataSuccessInfo{
        .sessionHandle = ReadU16(payload, 0),
        .avatarCount = payload[2],
    });
}

std::uint16_t CharacterCreateDatabaseError(std::int32_t result) noexcept {
    switch (result) {
        case -1: return 0x0182;
        case -2: return 0x0183;
        case -3: return 0x0184;
        default: return 0x0181;
    }
}

}
