#include "TW2012/Zone/PlayerItemTransactions.h"

namespace Shine::TW2012::Zone {

Result<PreparedItemRelocate> PrepareItemRelocate(
    const PlayerInventoryState& inventory,
    const Protocol::TW2012::ItemRelocateRequest& clientRequest,
    std::uint16_t lockIndex,
    std::uint32_t compatibilityLot) {
    using namespace Protocol::TW2012;

    if (clientRequest.sourceCell == clientRequest.destinationCell) {
        return Result<PreparedItemRelocate>::Failure(
            "TW2012 item relocation source and destination are identical");
    }

    const auto* item = inventory.Find(clientRequest.sourceCell);
    if (!item) {
        return Result<PreparedItemRelocate>::Failure(
            "TW2012 item relocation source slot has no durable item identity");
    }
    if (item->itemRegistrationNumber == 0U || item->itemId == 0U) {
        return Result<PreparedItemRelocate>::Failure(
            "TW2012 item relocation source has invalid durable item identity");
    }

    if (inventory.Find(clientRequest.destinationCell) != nullptr) {
        return Result<PreparedItemRelocate>::Failure(
            "TW2012 item relocation destination is occupied; ITEMDB exchange is required");
    }

    auto ownerFrom = inventory.OwnerForLocation(clientRequest.sourceCell);
    if (!ownerFrom.ok()) {
        return Result<PreparedItemRelocate>::Failure(ownerFrom.error());
    }
    auto ownerTo = inventory.OwnerForLocation(clientRequest.destinationCell);
    if (!ownerTo.ok()) {
        return Result<PreparedItemRelocate>::Failure(ownerTo.error());
    }

    ItemDbRelocateRequest request;
    request.route = ZoneRouteHeader{
        inventory.playerHandle(),
        inventory.characterRegistrationNumber(),
    };
    request.ownerA = ownerFrom.value();
    request.ownerB = ownerTo.value();
    request.lockIndex = lockIndex;
    request.itemRegistrationNumber = item->itemRegistrationNumber;
    request.newLocation = clientRequest.destinationCell;
    request.inventoryFrom = clientRequest.sourceCell;
    request.fromItemId = item->itemId;
    request.fromItemLot = compatibilityLot;

    return Result<PreparedItemRelocate>::Success(PreparedItemRelocate{
        .characterRequest = request,
        .sourceLocation = clientRequest.sourceCell,
        .destinationLocation = clientRequest.destinationCell,
    });
}

}
