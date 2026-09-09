#include "Protocol/TW2012/ItemDbPackets.h"

#include "Protocol/TW2012/Opcodes.h"

namespace Shine::Protocol::TW2012 {
namespace {

void AppendU16(ByteVector& out, std::uint16_t value) {
    out.push_back(static_cast<Byte>(value & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
}

void AppendU32(ByteVector& out, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32U; shift += 8U) {
        out.push_back(static_cast<Byte>((value >> shift) & 0xFFU));
    }
}

void AppendU64(ByteVector& out, std::uint64_t value) {
    for (unsigned shift = 0; shift < 64U; shift += 8U) {
        out.push_back(static_cast<Byte>((value >> shift) & 0xFFU));
    }
}

std::uint16_t ReadU16(ByteView bytes, std::size_t offset) {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(bytes[offset]) |
        (static_cast<std::uint16_t>(bytes[offset + 1]) << 8U));
}

std::uint32_t ReadU32(ByteView bytes, std::size_t offset) {
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4U; ++i) {
        value |= static_cast<std::uint32_t>(bytes[offset + i]) << (8U * i);
    }
    return value;
}

std::uint64_t ReadU64(ByteView bytes, std::size_t offset) {
    std::uint64_t value = 0;
    for (unsigned i = 0; i < 8U; ++i) {
        value |= static_cast<std::uint64_t>(bytes[offset + i]) << (8U * i);
    }
    return value;
}

ByteVector EncodeRouteAndWords(
    const ZoneRouteHeader& route,
    std::initializer_list<std::uint16_t> words) {
    auto out = EncodeZoneRouteHeader(route);
    out.reserve(out.size() + words.size() * 2U);
    for (const auto word : words) AppendU16(out, word);
    return out;
}

}

ByteVector EncodeItemDbRelocateRequest(const ItemDbRelocateRequest& request) {
    auto out = EncodeZoneRouteHeader(request.route);
    out.reserve(kItemDbRelocatePayloadSize);
    AppendU32(out, request.ownerA);
    AppendU32(out, request.ownerB);
    AppendU16(out, request.lockIndex);
    AppendU64(out, request.itemRegistrationNumber);
    AppendU16(out, request.newLocation);
    AppendU16(out, request.inventoryFrom);
    AppendU16(out, request.fromItemId);
    AppendU32(out, request.fromItemLot);
    return out;
}

Result<ItemDbRelocateRequest> DecodeItemDbRelocateRequest(ByteView payload) {
    if (payload.size() != kItemDbRelocatePayloadSize) {
        return Result<ItemDbRelocateRequest>::Failure(
            "TW2012 ITEMDB RELOC payload must be exactly 34 bytes");
    }
    auto route = DecodeZoneRouteHeader(payload.first(kZoneRouteHeaderSize));
    if (!route.ok()) return Result<ItemDbRelocateRequest>::Failure(route.error());

    ItemDbRelocateRequest request;
    request.route = route.value();
    std::size_t p = kZoneRouteHeaderSize;
    request.ownerA = ReadU32(payload, p); p += 4U;
    request.ownerB = ReadU32(payload, p); p += 4U;
    request.lockIndex = ReadU16(payload, p); p += 2U;
    request.itemRegistrationNumber = ReadU64(payload, p); p += 8U;
    request.newLocation = ReadU16(payload, p); p += 2U;
    request.inventoryFrom = ReadU16(payload, p); p += 2U;
    request.fromItemId = ReadU16(payload, p); p += 2U;
    request.fromItemLot = ReadU32(payload, p);
    return Result<ItemDbRelocateRequest>::Success(request);
}

Frame BuildItemDbRelocateSuccessAck(
    const ZoneRouteHeader& route,
    std::uint16_t lockIndex) {
    return Frame{kItemDbRelocateSuccessAck.wire, EncodeRouteAndWords(route, {lockIndex})};
}

Frame BuildItemDbRelocateFailureAck(
    const ZoneRouteHeader& route,
    std::uint16_t error,
    std::uint16_t lockIndex) {
    return Frame{kItemDbRelocateFailureAck.wire, EncodeRouteAndWords(route, {error, lockIndex})};
}

ByteVector EncodeItemDbOpenStorageRequest(const ItemDbOpenStorageRequest& request) {
    auto out = EncodeZoneRouteHeader(request.route);
    out.reserve(kItemDbOpenStoragePayloadSize);
    out.push_back(request.page);
    AppendU32(out, request.userRegistrationNumber);
    return out;
}

Result<ItemDbOpenStorageRequest> DecodeItemDbOpenStorageRequest(ByteView payload) {
    if (payload.size() != kItemDbOpenStoragePayloadSize) {
        return Result<ItemDbOpenStorageRequest>::Failure(
            "TW2012 ITEMDB OPENSTORAGE payload must be exactly 11 bytes");
    }
    auto route = DecodeZoneRouteHeader(payload.first(kZoneRouteHeaderSize));
    if (!route.ok()) return Result<ItemDbOpenStorageRequest>::Failure(route.error());
    ItemDbOpenStorageRequest request;
    request.route = route.value();
    request.page = payload[kZoneRouteHeaderSize];
    request.userRegistrationNumber = ReadU32(payload, kZoneRouteHeaderSize + 1U);
    return Result<ItemDbOpenStorageRequest>::Success(request);
}

Frame BuildItemDbOpenStorageFailureAck(
    const ZoneRouteHeader& route,
    std::uint16_t error) {
    return Frame{kItemDbOpenStorageFailureAck.wire, EncodeRouteAndWords(route, {error})};
}

Result<RoutedCharacterItemCommand> DecodeRoutedCharacterItemCommand(ByteView payload) {
    constexpr std::size_t kCommandHeaderSize = 3U;
    if (payload.size() < kZoneRouteHeaderSize + kCommandHeaderSize + kRetailZoneStateTrailerSize) {
        return Result<RoutedCharacterItemCommand>::Failure(
            "TW2012 routed Character item command is too short");
    }

    auto route = DecodeZoneRouteHeader(payload.first(kZoneRouteHeaderSize));
    if (!route.ok()) return Result<RoutedCharacterItemCommand>::Failure(route.error());

    RoutedCharacterItemCommand command;
    command.route = route.value();
    const auto header = kZoneRouteHeaderSize;
    command.packetOrder = payload[header];
    command.partMark = payload[header + 1U];
    command.itemCount = payload[header + 2U];

    const auto packedBegin = header + kCommandHeaderSize;
    const auto packedEnd = payload.size() - kRetailZoneStateTrailerSize;
    command.packedItems.assign(
        payload.begin() + static_cast<std::ptrdiff_t>(packedBegin),
        payload.begin() + static_cast<std::ptrdiff_t>(packedEnd));
    command.trailingBytes.assign(
        payload.begin() + static_cast<std::ptrdiff_t>(packedEnd),
        payload.end());
    return Result<RoutedCharacterItemCommand>::Success(std::move(command));
}

ByteVector EncodeRoutedCharacterItemCommand(const RoutedCharacterItemCommand& command) {
    auto out = EncodeZoneRouteHeader(command.route);
    out.reserve(
        out.size() + 3U + command.packedItems.size() + command.trailingBytes.size());
    out.push_back(command.packetOrder);
    out.push_back(command.partMark);
    out.push_back(command.itemCount);
    out.insert(out.end(), command.packedItems.begin(), command.packedItems.end());
    out.insert(out.end(), command.trailingBytes.begin(), command.trailingBytes.end());
    return out;
}

}
