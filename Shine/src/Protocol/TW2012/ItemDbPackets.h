#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/ZoneS2SPackets.h"

#include <cstdint>

namespace Shine::Protocol::TW2012 {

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
