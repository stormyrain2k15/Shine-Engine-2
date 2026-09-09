#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/ZoneS2SPackets.h"

#include <cstdint>

namespace Shine::Protocol::TW2012 {

// Target Character binary + target PDB/runtime evidence. These are internal
// Zone<->Character persistence packets, not the client-facing NC_ITEM lane.
inline constexpr OpcodeDef kItemDbRelocateRequest       = Define(0x0D28); // wire 0x3428
inline constexpr OpcodeDef kItemDbRelocateSuccessAck    = Define(0x0D29); // wire 0x3429
inline constexpr OpcodeDef kItemDbRelocateFailureAck    = Define(0x0D2A); // wire 0x342A
inline constexpr OpcodeDef kItemDbOpenStorageRequest    = Define(0x0D44); // wire 0x3444
inline constexpr OpcodeDef kItemDbOpenStorageFailureAck = Define(0x0D45); // wire 0x3445
inline constexpr OpcodeDef kItemDbOpenStorageAck        = Define(0x0D46); // wire 0x3446

// Target Character's Send_NC_CHAR_ITEM_CMD constructs wire 0x1017. The real
// WM->Zone handoff captured on TW2012 routes that item body as wire 0x102E.
inline constexpr OpcodeDef kCharacterDirectItemCommand = Define(0x0417); // target-specific wire 0x1017
inline constexpr OpcodeDef kCharacterZoneItemCommand   = Define(0x042E); // wire 0x102E

inline constexpr std::size_t kItemDbRelocateBodySize = 28;
inline constexpr std::size_t kItemDbRelocatePayloadSize = kZoneRouteHeaderSize + kItemDbRelocateBodySize;
inline constexpr std::size_t kItemDbOpenStoragePayloadSize = 11;

struct ItemDbRelocateRequest {
    ZoneRouteHeader route;
    std::uint32_t ownerA{};
    std::uint32_t ownerB{};
    std::uint16_t lockIndex{};
    std::uint64_t itemRegistrationNumber{};
    std::uint16_t newLocation{};
    std::uint16_t inventoryFrom{};
    std::uint16_t fromItemId{};
    std::uint32_t fromItemLot{};
};

struct ItemDbOpenStorageRequest {
    ZoneRouteHeader route;
    std::uint8_t page{};
    std::uint32_t userRegistrationNumber{};
};

struct RoutedCharacterItemCommand {
    ZoneRouteHeader route;
    std::uint8_t packetOrder{};
    std::uint8_t partMark{};
    std::uint8_t itemCount{};
    ByteVector packedItems;
    ByteVector trailingBytes;
};

[[nodiscard]] ByteVector EncodeItemDbRelocateRequest(const ItemDbRelocateRequest& request);
[[nodiscard]] Result<ItemDbRelocateRequest> DecodeItemDbRelocateRequest(ByteView payload);
[[nodiscard]] Frame BuildItemDbRelocateSuccessAck(
    const ZoneRouteHeader& route,
    std::uint16_t lockIndex);
[[nodiscard]] Frame BuildItemDbRelocateFailureAck(
    const ZoneRouteHeader& route,
    std::uint16_t error,
    std::uint16_t lockIndex);

[[nodiscard]] ByteVector EncodeItemDbOpenStorageRequest(const ItemDbOpenStorageRequest& request);
[[nodiscard]] Result<ItemDbOpenStorageRequest> DecodeItemDbOpenStorageRequest(ByteView payload);
[[nodiscard]] Frame BuildItemDbOpenStorageFailureAck(
    const ZoneRouteHeader& route,
    std::uint16_t error);

// Original Character emits direct 0x1017 item commands. WorldManager routes
// the same command body to Zone as 0x102E with NETPACKETZONEHEADER prepended.
// The item records are variable-sized by attribute type, so this parser pins
// the proven command header and preserves packed item bytes losslessly.
[[nodiscard]] Result<RoutedCharacterItemCommand> DecodeRoutedCharacterItemCommand(ByteView payload);
[[nodiscard]] ByteVector EncodeRoutedCharacterItemCommand(const RoutedCharacterItemCommand& command);

}
