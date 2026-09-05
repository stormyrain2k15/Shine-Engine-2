#include "Protocol/TW2012/CharacterDataPackets.h"

#include <algorithm>

namespace Shine::Protocol::TW2012 {
namespace {

void PutU16(ByteVector& out, std::size_t offset, std::uint16_t value) {
    out[offset] = static_cast<Byte>(value & 0xFFU);
    out[offset + 1] = static_cast<Byte>((value >> 8U) & 0xFFU);
}

void PutU32(ByteVector& out, std::size_t offset, std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) {
        out[offset + i] = static_cast<Byte>((value >> (8U * i)) & 0xFFU);
    }
}

void PutU64(ByteVector& out, std::size_t offset, std::uint64_t value) {
    for (std::size_t i = 0; i < 8; ++i) {
        out[offset + i] = static_cast<Byte>((value >> (8U * i)) & 0xFFU);
    }
}

std::uint16_t GetU16(ByteView bytes, std::size_t offset) {
    return static_cast<std::uint16_t>(bytes[offset]) |
        (static_cast<std::uint16_t>(bytes[offset + 1]) << 8U);
}

std::uint32_t GetU32(ByteView bytes, std::size_t offset) {
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        value |= static_cast<std::uint32_t>(bytes[offset + i]) << (8U * i);
    }
    return value;
}

std::uint64_t GetU64(ByteView bytes, std::size_t offset) {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < 8; ++i) {
        value |= static_cast<std::uint64_t>(bytes[offset + i]) << (8U * i);
    }
    return value;
}

template <std::size_t N>
void PutArray(ByteVector& out, std::size_t offset, const std::array<Byte, N>& value) {
    std::copy(value.begin(), value.end(), out.begin() + static_cast<std::ptrdiff_t>(offset));
}

template <std::size_t N>
std::array<Byte, N> GetArray(ByteView bytes, std::size_t offset) {
    std::array<Byte, N> value{};
    std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(offset), N, value.begin());
    return value;
}

} // namespace

ByteVector EncodeCharacterDataRequest(const CharacterDataRequest& request) {
    ByteVector out(kCharacterDataRequestPayloadSize, 0);
    PutU16(out, 0, request.sessionHandle);
    PutU32(out, 2, static_cast<std::uint32_t>(request.charNo));
    return out;
}

Result<CharacterDataRequest> DecodeCharacterDataRequest(ByteView payload) {
    if (payload.size() != kCharacterDataRequestPayloadSize) {
        return Result<CharacterDataRequest>::Failure(
            "TW2012 Character CHARDATA_REQ payload must be exactly 6 bytes");
    }
    const auto charNo = static_cast<std::int32_t>(GetU32(payload, 2));
    if (charNo <= 0) {
        return Result<CharacterDataRequest>::Failure("TW2012 Character CHARDATA_REQ charNo must be positive");
    }
    return Result<CharacterDataRequest>::Success(CharacterDataRequest{
        .sessionHandle = GetU16(payload, 0),
        .charNo = charNo,
    });
}

ByteVector EncodeCharacterBaseData(const CharacterBaseData& data) {
    ByteVector out(kCharacterBaseDataSize, 0);
    PutU32(out, 0, data.characterRegistrationNumber);
    PutArray(out, 4, data.characterId);
    out[20] = data.slot;
    out[21] = data.level;
    PutU64(out, 22, data.experience);
    PutU16(out, 30, data.currentPowerStone);
    PutU16(out, 32, data.currentGuardStone);
    PutU16(out, 34, data.currentHpStone);
    PutU16(out, 36, data.currentSpStone);
    PutU32(out, 38, data.currentHp);
    PutU32(out, 42, data.currentSp);
    PutU32(out, 46, data.fame);
    PutU64(out, 50, data.cen);
    PutArray(out, 58, data.currentMap);
    PutU32(out, 70, data.x);
    PutU32(out, 74, data.y);
    out[78] = data.direction;
    out[79] = data.strength;
    out[80] = data.constitute;
    out[81] = data.dexterity;
    out[82] = data.intelligence;
    out[83] = data.mentalPower;
    out[84] = data.redistributePoint;
    out[85] = data.pkYellowTime;
    PutU32(out, 86, data.pkCount);
    PutU16(out, 90, data.prisonMinutes);
    out[92] = data.adminLevel;
    PutU32(out, 93, data.flags);
    return out;
}

Result<CharacterBaseData> DecodeCharacterBaseData(ByteView payload) {
    if (payload.size() != kCharacterBaseDataSize) {
        return Result<CharacterBaseData>::Failure(
            "TW2012 PROTO_NC_CHAR_BASE_CMD must be exactly 97 bytes");
    }

    CharacterBaseData data;
    data.characterRegistrationNumber = GetU32(payload, 0);
    data.characterId = GetArray<16>(payload, 4);
    data.slot = payload[20];
    data.level = payload[21];
    data.experience = GetU64(payload, 22);
    data.currentPowerStone = GetU16(payload, 30);
    data.currentGuardStone = GetU16(payload, 32);
    data.currentHpStone = GetU16(payload, 34);
    data.currentSpStone = GetU16(payload, 36);
    data.currentHp = GetU32(payload, 38);
    data.currentSp = GetU32(payload, 42);
    data.fame = GetU32(payload, 46);
    data.cen = GetU64(payload, 50);
    data.currentMap = GetArray<12>(payload, 58);
    data.x = GetU32(payload, 70);
    data.y = GetU32(payload, 74);
    data.direction = payload[78];
    data.strength = payload[79];
    data.constitute = payload[80];
    data.dexterity = payload[81];
    data.intelligence = payload[82];
    data.mentalPower = payload[83];
    data.redistributePoint = payload[84];
    data.pkYellowTime = payload[85];
    data.pkCount = GetU32(payload, 86);
    data.prisonMinutes = GetU16(payload, 90);
    data.adminLevel = payload[92];
    data.flags = GetU32(payload, 93);
    return Result<CharacterBaseData>::Success(data);
}

ByteVector EncodeCharacterShapeData(const CharacterShapeData& data) {
    ByteVector out(kCharacterShapeDataSize, 0);
    out[0] = static_cast<Byte>(
        (data.race & 0x03U) |
        ((data.classId & 0x1FU) << 2U) |
        ((data.gender & 0x01U) << 7U));
    out[1] = data.hairType;
    out[2] = data.hairColor;
    out[3] = data.faceShape;
    return out;
}

Result<CharacterShapeData> DecodeCharacterShapeData(ByteView payload) {
    if (payload.size() != kCharacterShapeDataSize) {
        return Result<CharacterShapeData>::Failure(
            "TW2012 PROTO_AVATAR_SHAPE_INFO must be exactly 4 bytes");
    }
    CharacterShapeData data;
    data.race = static_cast<std::uint8_t>(payload[0] & 0x03U);
    data.classId = static_cast<std::uint8_t>((payload[0] >> 2U) & 0x1FU);
    data.gender = static_cast<std::uint8_t>((payload[0] >> 7U) & 0x01U);
    data.hairType = payload[1];
    data.hairColor = payload[2];
    data.faceShape = payload[3];
    return Result<CharacterShapeData>::Success(data);
}

ByteVector EncodeCharacterDataBaseResponse(
    std::uint16_t sessionHandle,
    const CharacterBaseData& base) {
    ByteVector out(kCharacterDataBasePayloadSize, 0);
    PutU16(out, 0, sessionHandle);
    const auto body = EncodeCharacterBaseData(base);
    std::copy(body.begin(), body.end(), out.begin() + 2);
    return out;
}

Result<CharacterDataBaseResponse> DecodeCharacterDataBaseResponse(ByteView payload) {
    if (payload.size() != kCharacterDataBasePayloadSize) {
        return Result<CharacterDataBaseResponse>::Failure(
            "TW2012 Character BASE response must be exactly 99 bytes");
    }
    auto base = DecodeCharacterBaseData(payload.subspan(2, kCharacterBaseDataSize));
    if (!base.ok()) return Result<CharacterDataBaseResponse>::Failure(base.error());
    return Result<CharacterDataBaseResponse>::Success(CharacterDataBaseResponse{
        .sessionHandle = GetU16(payload, 0),
        .base = base.value(),
    });
}

ByteVector EncodeCharacterDataShapeResponse(
    std::uint16_t sessionHandle,
    const CharacterShapeData& shape) {
    ByteVector out(kCharacterDataShapePayloadSize, 0);
    PutU16(out, 0, sessionHandle);
    const auto body = EncodeCharacterShapeData(shape);
    std::copy(body.begin(), body.end(), out.begin() + 2);
    return out;
}

Result<CharacterDataShapeResponse> DecodeCharacterDataShapeResponse(ByteView payload) {
    if (payload.size() != kCharacterDataShapePayloadSize) {
        return Result<CharacterDataShapeResponse>::Failure(
            "TW2012 Character SHAPE response must be exactly 6 bytes");
    }
    auto shape = DecodeCharacterShapeData(payload.subspan(2, kCharacterShapeDataSize));
    if (!shape.ok()) return Result<CharacterDataShapeResponse>::Failure(shape.error());
    return Result<CharacterDataShapeResponse>::Success(CharacterDataShapeResponse{
        .sessionHandle = GetU16(payload, 0),
        .shape = shape.value(),
    });
}

ByteVector EncodeCharacterDataAck(std::uint16_t sessionHandle) {
    ByteVector out(kCharacterDataAckPayloadSize, 0);
    PutU16(out, 0, sessionHandle);
    return out;
}

Result<std::uint16_t> DecodeCharacterDataAck(ByteView payload) {
    if (payload.size() != kCharacterDataAckPayloadSize) {
        return Result<std::uint16_t>::Failure(
            "TW2012 Character CHARDATA_ACK payload must be exactly 2 bytes");
    }
    return Result<std::uint16_t>::Success(GetU16(payload, 0));
}

} // namespace Shine::Protocol::TW2012
