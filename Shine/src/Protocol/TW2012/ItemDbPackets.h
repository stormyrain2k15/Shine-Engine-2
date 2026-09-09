#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/ZoneS2SPackets.h"

#include <cstdint>
#include <vector>

namespace Shine::Protocol::TW2012 {

inline constexpr OpcodeDef kItemDbRelocateRequest       = Define(0x0D28); // 0x3428
inline constexpr OpcodeDef kItemDbRelocateSuccessAck    = Define(0x0D29); // 0x3429
inline constexpr OpcodeDef kItemDbRelocateFailureAck    = Define(0x0D2A); // 0x342A
inline constexpr OpcodeDef kItemDbOpenStorageRequest    = Define(0x0D44); // 0x3444
inline constexpr OpcodeDef kItemDbOpenStorageFailureAck = Define(0x0D45); // 0x3445
inline constexpr OpcodeDef kItemDbOpenStorageAck        = Define(0x0D46); // 0x3446
inline constexpr OpcodeDef kCharacterDirectItemCommand = Define(0x0417); // 0x1017
inline constexpr OpcodeDef kCharacterZoneItemCommand   = Define(0x042E); // 0x102E

inline constexpr std::size_t kItemDbRelocateBodySize = 28;
inline constexpr std::size_t kItemDbRelocatePayloadSize =
    kZoneRouteHeaderSize + kItemDbRelocateBodySize;
inline constexpr std::size_t kItemDbOpenStoragePayloadSize = 12;

[[nodiscard]] constexpr std::uint8_t ItemStorageType(std::uint16_t location) noexcept {
    return static_cast<std::uint8_t>((location >> 10U) & 0x3FU);
}
[[nodiscard]] constexpr std::uint16_t ItemStorageSlot(std::uint16_t location) noexcept {
    return static_cast<std::uint16_t>(location & 0x03FFU);
}
[[nodiscard]] constexpr std::uint16_t PackItemStorage(
    std::uint8_t storageType,
    std::uint16_t storageSlot) noexcept {
    return static_cast<std::uint16_t>(
        ((static_cast<std::uint16_t>(storageType) & 0x3FU) << 10U) |
        (storageSlot & 0x03FFU));
}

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

struct ItemDbRelocateSuccessAck {
    ZoneRouteHeader route;
    std::uint16_t lockIndex{};
};

struct ItemDbRelocateFailureAck {
    ZoneRouteHeader route;
    std::uint16_t error{};
    std::uint16_t lockIndex{};
};

struct ItemDbRelocateReply {
    bool success{};
    std::uint16_t error{};
};

// Retail 0x3444: route + page + user registration number + open type.
struct ItemDbOpenStorageRequest {
    ZoneRouteHeader route;
    std::uint8_t page{};
    std::uint32_t userRegistrationNumber{};
    std::uint8_t openType{};
};

struct CharacterItemPacketRecord {
    std::uint8_t dataSize{};
    std::uint16_t location{};
    std::uint64_t itemRegistrationNumber{};
    std::uint16_t itemId{};
    ByteVector attributes;
};

struct RoutedCharacterItemCommand {
    ZoneRouteHeader route;
    std::uint8_t packetOrder{};
    std::uint8_t partMark{};
    std::vector<CharacterItemPacketRecord> items;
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
[[nodiscard]] Result<ItemDbRelocateSuccessAck> DecodeItemDbRelocateSuccessAck(ByteView payload);
[[nodiscard]] Result<ItemDbRelocateFailureAck> DecodeItemDbRelocateFailureAck(ByteView payload);
[[nodiscard]] Result<ItemDbRelocateReply> ValidateItemDbRelocateReply(
    const ItemDbRelocateRequest& request,
    const Frame& frame);

[[nodiscard]] ByteVector EncodeItemDbOpenStorageRequest(const ItemDbOpenStorageRequest& request);
[[nodiscard]] Result<ItemDbOpenStorageRequest> DecodeItemDbOpenStorageRequest(ByteView payload);
[[nodiscard]] Frame BuildItemDbOpenStorageFailureAck(
    const ZoneRouteHeader& route,
    std::uint16_t error);

[[nodiscard]] Result<RoutedCharacterItemCommand> DecodeRoutedCharacterItemCommand(ByteView payload);
[[nodiscard]] ByteVector EncodeRoutedCharacterItemCommand(const RoutedCharacterItemCommand& command);

}
