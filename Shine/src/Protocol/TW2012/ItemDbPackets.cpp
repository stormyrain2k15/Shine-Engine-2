#include "Protocol/TW2012/ItemDbPackets.h"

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

Result<ItemDbRelocateSuccessAck> DecodeItemDbRelocateSuccessAck(ByteView payload) {
    constexpr std::size_t kPayloadSize = kZoneRouteHeaderSize + 2U;
    if (payload.size() != kPayloadSize) {
        return Result<ItemDbRelocateSuccessAck>::Failure(
            "TW2012 ITEMDB RELOCSUC_ACK payload must be exactly 8 bytes");
    }
    auto route = DecodeZoneRouteHeader(payload.first(kZoneRouteHeaderSize));
    if (!route.ok()) return Result<ItemDbRelocateSuccessAck>::Failure(route.error());
    return Result<ItemDbRelocateSuccessAck>::Success(ItemDbRelocateSuccessAck{
        .route = route.value(),
        .lockIndex = ReadU16(payload, kZoneRouteHeaderSize),
    });
}

Result<ItemDbRelocateFailureAck> DecodeItemDbRelocateFailureAck(ByteView payload) {
    constexpr std::size_t kPayloadSize = kZoneRouteHeaderSize + 4U;
    if (payload.size() != kPayloadSize) {
        return Result<ItemDbRelocateFailureAck>::Failure(
            "TW2012 ITEMDB RELOCFAIL_ACK payload must be exactly 10 bytes");
    }
    auto route = DecodeZoneRouteHeader(payload.first(kZoneRouteHeaderSize));
    if (!route.ok()) return Result<ItemDbRelocateFailureAck>::Failure(route.error());
    return Result<ItemDbRelocateFailureAck>::Success(ItemDbRelocateFailureAck{
        .route = route.value(),
        .error = ReadU16(payload, kZoneRouteHeaderSize),
        .lockIndex = ReadU16(payload, kZoneRouteHeaderSize + 2U),
    });
}

ByteVector EncodeItemDbOpenStorageRequest(const ItemDbOpenStorageRequest& request) {
    auto out = EncodeZoneRouteHeader(request.route);
    out.reserve(kItemDbOpenStoragePayloadSize);
    out.push_back(request.page);
    AppendU32(out, request.userRegistrationNumber);
    out.push_back(request.openType);
    return out;
}

Result<ItemDbOpenStorageRequest> DecodeItemDbOpenStorageRequest(ByteView payload) {
    if (payload.size() != kItemDbOpenStoragePayloadSize) {
        return Result<ItemDbOpenStorageRequest>::Failure(
            "TW2012 ITEMDB OPENSTORAGE payload must be exactly 12 bytes");
    }
    auto route = DecodeZoneRouteHeader(payload.first(kZoneRouteHeaderSize));
    if (!route.ok()) return Result<ItemDbOpenStorageRequest>::Failure(route.error());

    ItemDbOpenStorageRequest request;
    request.route = route.value();
    request.page = payload[kZoneRouteHeaderSize];
    request.userRegistrationNumber = ReadU32(payload, kZoneRouteHeaderSize + 1U);
    request.openType = payload[kZoneRouteHeaderSize + 5U];
    return Result<ItemDbOpenStorageRequest>::Success(request);
}

Frame BuildItemDbOpenStorageFailureAck(
    const ZoneRouteHeader& route,
    std::uint16_t error) {
    return Frame{kItemDbOpenStorageFailureAck.wire, EncodeRouteAndWords(route, {error})};
}

Result<RoutedCharacterItemCommand> DecodeRoutedCharacterItemCommand(ByteView payload) {
    constexpr std::size_t kFixedHeaderSize = kZoneRouteHeaderSize + 3U;
    constexpr std::size_t kRetailTrailerSize = 2U;
    constexpr std::size_t kMinimumRecordDataSize = 12U;

    if (payload.size() < kFixedHeaderSize + kRetailTrailerSize) {
        return Result<RoutedCharacterItemCommand>::Failure(
            "TW2012 routed Character item command is too short");
    }

    auto route = DecodeZoneRouteHeader(payload.first(kZoneRouteHeaderSize));
    if (!route.ok()) return Result<RoutedCharacterItemCommand>::Failure(route.error());

    RoutedCharacterItemCommand command;
    command.route = route.value();
    command.packetOrder = payload[kZoneRouteHeaderSize];
    command.partMark = payload[kZoneRouteHeaderSize + 1U];
    const auto itemCount = static_cast<std::size_t>(payload[kZoneRouteHeaderSize + 2U]);
    command.items.reserve(itemCount);

    std::size_t p = kFixedHeaderSize;
    const auto recordsEnd = payload.size() - kRetailTrailerSize;
    for (std::size_t index = 0; index < itemCount; ++index) {
        if (p >= recordsEnd) {
            return Result<RoutedCharacterItemCommand>::Failure(
                "TW2012 routed Character item command ended before declared item count");
        }

        const auto dataSize = static_cast<std::size_t>(payload[p]);
        if (dataSize < kMinimumRecordDataSize) {
            return Result<RoutedCharacterItemCommand>::Failure(
                "TW2012 Character item record datasize is smaller than location/key/itemId");
        }
        const auto recordEnd = p + 1U + dataSize;
        if (recordEnd > recordsEnd) {
            return Result<RoutedCharacterItemCommand>::Failure(
                "TW2012 Character item record exceeds routed item payload");
        }

        CharacterItemPacketRecord item;
        item.dataSize = payload[p];
        item.location = ReadU16(payload, p + 1U);
        item.itemRegistrationNumber = ReadU64(payload, p + 3U);
        item.itemId = ReadU16(payload, p + 11U);
        item.attributes.assign(
            payload.begin() + static_cast<std::ptrdiff_t>(p + 13U),
            payload.begin() + static_cast<std::ptrdiff_t>(recordEnd));
        command.items.push_back(std::move(item));
        p = recordEnd;
    }

    if (p != recordsEnd) {
        return Result<RoutedCharacterItemCommand>::Failure(
            "TW2012 routed Character item command has bytes between item records and trailer");
    }

    command.trailingBytes.assign(
        payload.begin() + static_cast<std::ptrdiff_t>(recordsEnd),
        payload.end());
    return Result<RoutedCharacterItemCommand>::Success(std::move(command));
}

ByteVector EncodeRoutedCharacterItemCommand(const RoutedCharacterItemCommand& command) {
    auto out = EncodeZoneRouteHeader(command.route);
    std::size_t itemBytes = 0;
    for (const auto& item : command.items) itemBytes += 13U + item.attributes.size();
    out.reserve(out.size() + 3U + itemBytes + command.trailingBytes.size());
    out.push_back(command.packetOrder);
    out.push_back(command.partMark);
    out.push_back(static_cast<Byte>(command.items.size() & 0xFFU));

    for (const auto& item : command.items) {
        const auto dataSize = static_cast<Byte>(12U + item.attributes.size());
        out.push_back(dataSize);
        AppendU16(out, item.location);
        AppendU64(out, item.itemRegistrationNumber);
        AppendU16(out, item.itemId);
        out.insert(out.end(), item.attributes.begin(), item.attributes.end());
    }
    out.insert(out.end(), command.trailingBytes.begin(), command.trailingBytes.end());
    return out;
}

}
