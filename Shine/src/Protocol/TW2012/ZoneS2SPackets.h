#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/TW2012/Opcodes.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace Shine::Protocol::TW2012 {

inline constexpr OpcodeDef kCharacterRegisterNumberRequest = Define(0x044B);
inline constexpr OpcodeDef kCharacterRegisterNumberAck     = Define(0x044C);
inline constexpr OpcodeDef kZoneCharacterDataRequest       = Define(0x041C);
inline constexpr OpcodeDef kZoneCharacterDataAck           = Define(0x041D);
inline constexpr OpcodeDef kZoneCharacterBaseCommand       = Define(0x041F);
inline constexpr OpcodeDef kZoneCharacterShapeCommand      = Define(0x0420);

inline constexpr std::size_t kZoneRouteHeaderSize = 6;
inline constexpr std::size_t kZoneCharacterLoginKeySize = 18;
inline constexpr std::size_t kCharacterRegisterNumberAckSize = 26;
inline constexpr std::size_t kRetailZoneStateTrailerSize = 2;

struct ZoneRouteHeader {
    std::uint16_t playerHandle{};
    std::uint32_t registrationNumber{};
};

struct ZoneCharacterLoginKey {
    std::uint16_t worldManagerHandle{};
    std::array<Byte, 16> characterId{};
};

struct CharacterRegisterNumberAck {
    std::uint32_t userRegistrationNumber{};
    std::uint32_t characterRegistrationNumber{};
    ZoneCharacterLoginKey login;
};

struct RoutedZonePayload {
    ZoneRouteHeader route;
    ByteVector body;
    ByteVector trailingBytes;
};

[[nodiscard]] ByteVector EncodeZoneRouteHeader(const ZoneRouteHeader& route);
[[nodiscard]] Result<ZoneRouteHeader> DecodeZoneRouteHeader(ByteView payload);

[[nodiscard]] ByteVector EncodeZoneCharacterLoginKey(const ZoneCharacterLoginKey& key);
[[nodiscard]] Result<ZoneCharacterLoginKey> DecodeZoneCharacterLoginKey(ByteView payload);

[[nodiscard]] ByteVector EncodeCharacterRegisterNumberAck(const CharacterRegisterNumberAck& ack);
[[nodiscard]] Result<CharacterRegisterNumberAck> DecodeCharacterRegisterNumberAck(ByteView payload);

[[nodiscard]] ByteVector EncodeRoutedZonePayload(const ZoneRouteHeader& route, ByteView body);
[[nodiscard]] Result<RoutedZonePayload> DecodeRoutedZonePayload(ByteView payload, std::size_t expectedBodySize);
[[nodiscard]] Result<RoutedZonePayload> DecodeRetailRoutedZoneStatePayload(
    ByteView payload,
    std::size_t expectedBodySize);

[[nodiscard]] ByteVector EncodeZoneCharacterDataAck(std::uint16_t worldManagerHandle);
[[nodiscard]] Result<std::uint16_t> DecodeZoneCharacterDataAck(ByteView payload);

}
