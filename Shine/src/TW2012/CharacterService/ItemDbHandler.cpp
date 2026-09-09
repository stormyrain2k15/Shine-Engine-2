#include "TW2012/CharacterService/ItemDbHandler.h"

#include "Protocol/TW2012/ItemDbPackets.h"

#include <limits>

namespace Shine::TW2012::CharacterService {
namespace {

std::uint16_t RelocateFailureCode(ItemRelocateStatus status) {
    switch (status) {
    case ItemRelocateStatus::NotFound:       return 0x0247U;
    case ItemRelocateStatus::OwnerMismatch:  return 0x0248U;
    case ItemRelocateStatus::DatabaseFailure:return 0x0249U;
    case ItemRelocateStatus::Success:         break;
    }
    return 0x0249U;
}

}

ItemDbHandler::ItemDbHandler(ICharacterRepository& repository) noexcept
    : repository_(repository) {}

Result<Protocol::Frame> ItemDbHandler::Handle(const Protocol::Frame& frame) {
    using namespace Protocol::TW2012;

    if (frame.opcode != kItemDbRelocateRequest.wire) {
        return Result<Protocol::Frame>::Failure(
            "TW2012 Character ITEMDB handler does not own this opcode");
    }

    auto request = DecodeItemDbRelocateRequest(frame.payload);
    if (!request.ok()) {
        return Result<Protocol::Frame>::Failure(request.error());
    }

    if (request.value().itemRegistrationNumber ==
        std::numeric_limits<std::uint64_t>::max()) {
        return Result<Protocol::Frame>::Success(
            BuildItemDbRelocateFailureAck(
                request.value().route,
                0x0245U,
                request.value().lockIndex));
    }

    DurableItemRelocateRequest durable;
    durable.itemKey = request.value().itemRegistrationNumber;
    durable.ownerFrom = request.value().ownerA;
    durable.ownerTo = request.value().ownerB;
    durable.sourceLocation = request.value().inventoryFrom;
    durable.destinationLocation = request.value().newLocation;
    durable.itemId = request.value().fromItemId;
    durable.lot = request.value().fromItemLot;

    const auto status = repository_.RelocateItem(durable);
    if (status == ItemRelocateStatus::Success) {
        return Result<Protocol::Frame>::Success(
            BuildItemDbRelocateSuccessAck(
                request.value().route,
                request.value().lockIndex));
    }

    return Result<Protocol::Frame>::Success(
        BuildItemDbRelocateFailureAck(
            request.value().route,
            RelocateFailureCode(status),
            request.value().lockIndex));
}

}
