#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/TW2012/Opcodes.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace Shine::Protocol::TW2012 {

// Original 2012 Character-service mini-chain used by fc_NC_CHAR_CHARDATA_REQ.
inline constexpr OpcodeDef kCharacterDataRequest      = Define(0x0404); // wire 0x1004
inline constexpr OpcodeDef kCharacterDataAck          = Define(0x0405); // wire 0x1005
inline constexpr OpcodeDef kCharacterDataFailAck      = Define(0x0406); // wire 0x1006
inline constexpr OpcodeDef kCharacterDataBaseCommand  = Define(0x0407); // wire 0x1007
inline constexpr OpcodeDef kCharacterDataShapeCommand = Define(0x0408); // wire 0x1008

inline constexpr std::size_t kCharacterBaseDataSize = 97;
inline constexpr std::size_t kCharacterShapeDataSize = 4;
inline constexpr std::size_t kCharacterDataRequestPayloadSize = 6;
inline constexpr std::size_t kCharacterDataAckPayloadSize = 2;
inline constexpr std::size_t kCharacterDataBasePayloadSize = 2 + kCharacterBaseDataSize;
inline constexpr std::size_t kCharacterDataShapePayloadSize = 2 + kCharacterShapeDataSize;

struct CharacterDataRequest {
    std::uint16_t sessionHandle{};
    std::int32_t charNo{};
};

// Matches 2012 CN PROTO_NC_CHAR_BASE_CMD byte-for-byte. Character Service's
// p_Char_GetAllData loader places nCharNo in the first dword; WorldManager
// replaces that value with the runtime character registration number before
// forwarding the same 97-byte body to Zone as 0x101F.
struct CharacterBaseData {
    std::uint32_t characterRegistrationNumber{};
    std::array<Byte, 16> characterId{};
    std::uint8_t slot{};
    std::uint8_t level{};
    std::uint64_t experience{};
    std::uint16_t currentPowerStone{};
    std::uint16_t currentGuardStone{};
    std::uint16_t currentHpStone{};
    std::uint16_t currentSpStone{};
    std::uint32_t currentHp{};
    std::uint32_t currentSp{};
    std::uint32_t fame{};
    std::uint64_t cen{};
    std::array<Byte, 12> currentMap{};
    std::uint32_t x{};
    std::uint32_t y{};
    std::uint8_t direction{};
    std::uint8_t strength{};
    std::uint8_t constitute{};
    std::uint8_t dexterity{};
    std::uint8_t intelligence{};
    std::uint8_t mentalPower{};
    std::uint8_t redistributePoint{};
    std::uint8_t pkYellowTime{};
    std::uint32_t pkCount{};
    std::uint16_t prisonMinutes{};
    std::uint8_t adminLevel{};
    std::uint32_t flags{};
};

struct CharacterShapeData {
    std::uint8_t race{};
    std::uint8_t classId{};
    std::uint8_t gender{};
    std::uint8_t hairType{};
    std::uint8_t hairColor{};
    std::uint8_t faceShape{};
};

struct CharacterStateData {
    CharacterBaseData base;
    CharacterShapeData shape;
};

struct CharacterDataBaseResponse {
    std::uint16_t sessionHandle{};
    CharacterBaseData base;
};

struct CharacterDataShapeResponse {
    std::uint16_t sessionHandle{};
    CharacterShapeData shape;
};

[[nodiscard]] ByteVector EncodeCharacterDataRequest(const CharacterDataRequest& request);
[[nodiscard]] Result<CharacterDataRequest> DecodeCharacterDataRequest(ByteView payload);

[[nodiscard]] ByteVector EncodeCharacterBaseData(const CharacterBaseData& data);
[[nodiscard]] Result<CharacterBaseData> DecodeCharacterBaseData(ByteView payload);

[[nodiscard]] ByteVector EncodeCharacterShapeData(const CharacterShapeData& data);
[[nodiscard]] Result<CharacterShapeData> DecodeCharacterShapeData(ByteView payload);

[[nodiscard]] ByteVector EncodeCharacterDataBaseResponse(
    std::uint16_t sessionHandle,
    const CharacterBaseData& base);
[[nodiscard]] Result<CharacterDataBaseResponse> DecodeCharacterDataBaseResponse(ByteView payload);

[[nodiscard]] ByteVector EncodeCharacterDataShapeResponse(
    std::uint16_t sessionHandle,
    const CharacterShapeData& shape);
[[nodiscard]] Result<CharacterDataShapeResponse> DecodeCharacterDataShapeResponse(ByteView payload);

[[nodiscard]] ByteVector EncodeCharacterDataAck(std::uint16_t sessionHandle);
[[nodiscard]] Result<std::uint16_t> DecodeCharacterDataAck(ByteView payload);

} // namespace Shine::Protocol::TW2012
