#include "Protocol/TW2012/ZonePackets.h"

#include "Protocol/TW2012/XorCipher.h"

#include <algorithm>
#include <string_view>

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

void PutU32(ByteVector& out, std::size_t offset, std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) {
        out[offset + i] = static_cast<Byte>((value >> (8U * i)) & 0xFFU);
    }
}

Byte HexNibble(char value) {
    if (value >= '0' && value <= '9') return static_cast<Byte>(value - '0');
    if (value >= 'a' && value <= 'f') return static_cast<Byte>(value - 'a' + 10);
    if (value >= 'A' && value <= 'F') return static_cast<Byte>(value - 'A' + 10);
    return 0;
}

ByteVector HexBytes(std::string_view hex) {
    ByteVector out;
    out.reserve(hex.size() / 2U);
    for (std::size_t i = 0; i + 1U < hex.size(); i += 2U) {
        out.push_back(static_cast<Byte>((HexNibble(hex[i]) << 4U) | HexNibble(hex[i + 1U])));
    }
    return out;
}

}

Result<bool> ValidateZoneSeedRequest(ByteView payload) {
    if (!payload.empty()) {
        return Result<bool>::Failure("TW Zone SEED_REQ payload must be empty");
    }
    return Result<bool>::Success(true);
}

Result<ByteVector> EncodeZoneSeedAck(std::uint16_t xorPosition) {
    if (xorPosition >= XorCipher::kTableSize) {
        return Result<ByteVector>::Failure("TW Zone XOR position must be in range 0..498");
    }

    ByteVector payload;
    payload.reserve(2);
    payload.push_back(static_cast<Byte>(xorPosition & 0xFFU));
    payload.push_back(static_cast<Byte>((xorPosition >> 8U) & 0xFFU));
    return Result<ByteVector>::Success(std::move(payload));
}

Result<MapLoginRequest> ParseMapLoginRequest(ByteView payload) {
    if (payload.size() != kMapLoginRequestPayloadSize) {
        return Result<MapLoginRequest>::Failure(
            "TW2012 MAP_LOGIN_REQ payload must be exactly 978 bytes");
    }

    MapLoginRequest request;
    request.worldManagerHandle = static_cast<std::uint16_t>(payload[0]) |
        (static_cast<std::uint16_t>(payload[1]) << 8U);

    std::copy_n(
        payload.begin() + static_cast<std::ptrdiff_t>(kMapLoginCharacterIdOffset),
        kMapLoginCharacterIdSize,
        request.characterId.begin());

    std::size_t characterLength = 0;
    while (characterLength < request.characterId.size() &&
           request.characterId[characterLength] != 0) {
        ++characterLength;
    }
    request.characterIdText.assign(
        reinterpret_cast<const char*>(request.characterId.data()),
        characterLength);

    request.checksum.assign(
        payload.begin() + static_cast<std::ptrdiff_t>(kMapLoginChecksumOffset),
        payload.end());

    return Result<MapLoginRequest>::Success(std::move(request));
}

ByteVector EncodeMapLoginAck(const MapLoginAck& ack) {
    ByteVector payload;
    payload.reserve(kMapLoginAckPayloadSize);
    AppendU16(payload, ack.characterHandle);
    payload.insert(payload.end(), ack.parameterData.begin(), ack.parameterData.end());
    AppendU32(payload, ack.x);
    AppendU32(payload, ack.y);
    return payload;
}

std::vector<Frame> BuildRetailMapLoginBootstrapFrames(
    const CharacterBaseData& base,
    const CharacterShapeData& shape) {
    const auto charReg = base.characterRegistrationNumber;

    ByteVector questDoing(6, 0);
    PutU32(questDoing, 0, charReg);
    questDoing[4] = 1;

    ByteVector questDone(6, 0);
    PutU32(questDone, 0, charReg);

    ByteVector questRead(6, 0);
    PutU32(questRead, 0, charReg);

    ByteVector questRepeat(6, 0);
    PutU32(questRepeat, 0, charReg);

    static const ByteVector kStarterSkills = HexBytes(
        "00030700000000000700b80b00000000000000000000cc0b00000000000000000000"
        "606d00000000000000000000616d0000000000000000000049710000000000000000"
        "0000167200000000000000000000177200000000000000000000");
    auto skills = kStarterSkills;
    PutU32(skills, 4, charReg);

    static const ByteVector kInventory0 = HexBytes(
        "050905180024dc050000000000000000000000000a047cc133a90100180124dd050000"
        "000000000000000000000a087cc133a90100180224de05000000000000000000000000"
        "0a0c7cc133a901000c0324b3b30000000000000000480424941100000000000000ffff"
        "00000000ffff00000000ffff00000000ffff0000000000000000000000000000000000"
        "ffffffffffffffffff000000000000000a147cc133a90100");
    static const ByteVector kInventory1 = HexBytes(
        "010805480c20d60600000000000000ffff00000000ffff00000000ffff00000000ffff"
        "0000000000000000000000000000000000ffffffffffffffffff000000000000000a00"
        "7cc133a90100");
    static const ByteVector kInventory2 = HexBytes("000f2d");
    static const ByteVector kGambleCoin = HexBytes("00000000000000001027000000000000");

    return {
        Frame{0x1038, EncodeCharacterBaseData(base)},
        Frame{0x1039, EncodeCharacterShapeData(shape)},
        Frame{0x103A, std::move(questDoing)},
        Frame{0x103B, std::move(questDone)},
        Frame{0x10CE, std::move(questRead)},
        Frame{0x10D7, std::move(questRepeat)},
        Frame{0x103D, std::move(skills)},
        Frame{0x103E, ByteVector(2, 0)},
        Frame{0x1047, kInventory0},
        Frame{0x1047, kInventory1},
        Frame{0x1047, kInventory2},
        Frame{0x1049, ByteVector(6, 0)},
        Frame{0x104A, ByteVector(2, 0)},
        Frame{0x1048, ByteVector(4, 0xFF)},
        Frame{0x10DE, kGambleCoin},
    };
}

}
