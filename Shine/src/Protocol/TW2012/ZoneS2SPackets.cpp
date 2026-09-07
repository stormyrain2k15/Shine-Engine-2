#include "Protocol/TW2012/ZoneS2SPackets.h"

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

Result<RoutedZonePayload> DecodeRoutedZonePayloadParts(
    ByteView payload,
    std::size_t expectedBodySize,
    std::size_t trailingSize) {
    const auto expectedSize = kZoneRouteHeaderSize + expectedBodySize + trailingSize;
    if (payload.size() != expectedSize) {
        return Result<RoutedZonePayload>::Failure("TW2012 routed Zone payload has unexpected size");
    }

    auto route = DecodeZoneRouteHeader(payload.first(kZoneRouteHeaderSize));
    if (!route.ok()) {
        return Result<RoutedZonePayload>::Failure(route.error());
    }

    RoutedZonePayload decoded;
    decoded.route = route.value();
    const auto bodyBegin = payload.begin() + static_cast<std::ptrdiff_t>(kZoneRouteHeaderSize);
    const auto bodyEnd = bodyBegin + static_cast<std::ptrdiff_t>(expectedBodySize);
    decoded.body.assign(bodyBegin, bodyEnd);
    decoded.trailingBytes.assign(bodyEnd, payload.end());
    return Result<RoutedZonePayload>::Success(std::move(decoded));
}

}

ByteVector EncodeZoneRouteHeader(const ZoneRouteHeader& route) {
    ByteVector out;
    out.reserve(kZoneRouteHeaderSize);
    AppendU16(out, route.playerHandle);
    AppendU32(out, route.registrationNumber);
    return out;
}

Result<ZoneRouteHeader> DecodeZoneRouteHeader(ByteView payload) {
    if (payload.size() != kZoneRouteHeaderSize) {
        return Result<ZoneRouteHeader>::Failure("TW2012 Zone route header must be exactly 6 bytes");
    }
    return Result<ZoneRouteHeader>::Success(ZoneRouteHeader{
        .playerHandle = ReadU16(payload, 0),
        .registrationNumber = ReadU32(payload, 2),
    });
}

ByteVector EncodeZoneCharacterLoginKey(const ZoneCharacterLoginKey& key) {
    ByteVector out;
    out.reserve(kZoneCharacterLoginKeySize);
    AppendU16(out, key.worldManagerHandle);
    out.insert(out.end(), key.characterId.begin(), key.characterId.end());
    return out;
}

Result<ZoneCharacterLoginKey> DecodeZoneCharacterLoginKey(ByteView payload) {
    if (payload.size() != kZoneCharacterLoginKeySize) {
        return Result<ZoneCharacterLoginKey>::Failure("TW2012 Zone character login key must be exactly 18 bytes");
    }

    ZoneCharacterLoginKey key;
    key.worldManagerHandle = ReadU16(payload, 0);
    for (std::size_t i = 0; i < key.characterId.size(); ++i) {
        key.characterId[i] = payload[2 + i];
    }
    return Result<ZoneCharacterLoginKey>::Success(key);
}

ByteVector EncodeCharacterRegisterNumberAck(const CharacterRegisterNumberAck& ack) {
    ByteVector out;
    out.reserve(kCharacterRegisterNumberAckSize);
    AppendU32(out, ack.userRegistrationNumber);
    AppendU32(out, ack.characterRegistrationNumber);
    const auto key = EncodeZoneCharacterLoginKey(ack.login);
    out.insert(out.end(), key.begin(), key.end());
    return out;
}

Result<CharacterRegisterNumberAck> DecodeCharacterRegisterNumberAck(ByteView payload) {
    if (payload.size() != kCharacterRegisterNumberAckSize) {
        return Result<CharacterRegisterNumberAck>::Failure("TW2012 character registration ACK must be exactly 26 bytes");
    }

    auto key = DecodeZoneCharacterLoginKey(payload.subspan(8, kZoneCharacterLoginKeySize));
    if (!key.ok()) {
        return Result<CharacterRegisterNumberAck>::Failure(key.error());
    }

    return Result<CharacterRegisterNumberAck>::Success(CharacterRegisterNumberAck{
        .userRegistrationNumber = ReadU32(payload, 0),
        .characterRegistrationNumber = ReadU32(payload, 4),
        .login = key.value(),
    });
}

ByteVector EncodeRoutedZonePayload(const ZoneRouteHeader& route, ByteView body) {
    auto out = EncodeZoneRouteHeader(route);
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

Result<RoutedZonePayload> DecodeRoutedZonePayload(ByteView payload, std::size_t expectedBodySize) {
    return DecodeRoutedZonePayloadParts(payload, expectedBodySize, 0);
}

Result<RoutedZonePayload> DecodeRetailRoutedZoneStatePayload(
    ByteView payload,
    std::size_t expectedBodySize) {
    const auto exactSize = kZoneRouteHeaderSize + expectedBodySize;
    if (payload.size() == exactSize) {
        return DecodeRoutedZonePayloadParts(payload, expectedBodySize, 0);
    }
    if (payload.size() == exactSize + kRetailZoneStateTrailerSize) {
        return DecodeRoutedZonePayloadParts(
            payload,
            expectedBodySize,
            kRetailZoneStateTrailerSize);
    }
    return Result<RoutedZonePayload>::Failure(
        "TW2012 retail routed Zone state payload has unexpected size");
}

ByteVector EncodeZoneCharacterDataAck(std::uint16_t worldManagerHandle) {
    ByteVector out;
    out.reserve(2);
    AppendU16(out, worldManagerHandle);
    return out;
}

Result<std::uint16_t> DecodeZoneCharacterDataAck(ByteView payload) {
    if (payload.size() != 2) {
        return Result<std::uint16_t>::Failure("TW2012 Zone character data ACK must be exactly 2 bytes");
    }
    return Result<std::uint16_t>::Success(ReadU16(payload, 0));
}

}
