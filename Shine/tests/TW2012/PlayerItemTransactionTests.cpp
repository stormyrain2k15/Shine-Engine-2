#include "TestSupport.h"
#include "Protocol/TW2012/ItemDbPackets.h"
#include "TW2012/Zone/PlayerInventoryState.h"
#include "TW2012/Zone/PlayerItemTransactions.h"

using namespace Shine;
using namespace Shine::Protocol::TW2012;
using namespace Shine::TW2012::Zone;

namespace {

RoutedCharacterItemCommand MakeInventoryCommand() {
    RoutedCharacterItemCommand command;
    command.route = ZoneRouteHeader{2U, 26U};
    command.packetOrder = 0x80U;
    command.partMark = 1U;

    CharacterItemPacketRecord item;
    item.location = 0x2404U;
    item.itemRegistrationNumber = 119700781020744192ULL;
    item.itemId = 4500U;
    item.dataSize = 0x50U;
    item.attributes.resize(68U, 0U);
    command.items.push_back(item);
    return command;
}

}

int main() {
    PlayerInventoryState inventory(2U, 26U, 3U);
    auto applied = inventory.Apply(MakeInventoryCommand());
    CHECK(applied.ok());

    // Literal TW retail long-capture move: character inventory 0x2404 ->
    // account storage 0x1801. Zone resolves durable identity from its
    // Character-provided item cache before constructing 0x3428.
    const ItemRelocateRequest client{0x2404U, 0x1801U};
    auto prepared = PrepareItemRelocate(inventory, client, 5U, 1U);
    CHECK(prepared.ok());
    if (prepared.ok()) {
        const auto& request = prepared.value().characterRequest;
        CHECK(request.route.playerHandle == 2U);
        CHECK(request.route.registrationNumber == 26U);
        CHECK(request.ownerA == 26U);
        CHECK(request.ownerB == 3U);
        CHECK(request.lockIndex == 5U);
        CHECK(request.itemRegistrationNumber == 119700781020744192ULL);
        CHECK(request.newLocation == 0x1801U);
        CHECK(request.inventoryFrom == 0x2404U);
        CHECK(request.fromItemId == 4500U);
        CHECK(request.fromItemLot == 1U);

        const ByteVector expected{
            0x02U,0x00U,0x1AU,0x00U,0x00U,0x00U,
            0x1AU,0x00U,0x00U,0x00U,
            0x03U,0x00U,0x00U,0x00U,
            0x05U,0x00U,
            0x00U,0x0AU,0x14U,0xE4U,0x39U,0x43U,0xA9U,0x01U,
            0x01U,0x18U,
            0x04U,0x24U,
            0x94U,0x11U,
            0x01U,0x00U,0x00U,0x00U,
        };
        CHECK(EncodeItemDbRelocateRequest(request) == expected);
    }

    // Missing source identity must fail closed; Zone cannot synthesize an
    // item key from a client slot number.
    CHECK(!PrepareItemRelocate(
        inventory, ItemRelocateRequest{0x2405U, 0x1801U}, 6U, 0U).ok());

    // Relocate is not exchange. An occupied destination takes the separate
    // ITEMDB_EXCHANGE family proven in the same retail capture.
    auto occupied = MakeInventoryCommand();
    occupied.items.front().location = 0x1801U;
    occupied.items.front().itemRegistrationNumber = 0x0123456789ABCDEFULL;
    occupied.items.front().itemId = 1750U;
    CHECK(inventory.Apply(occupied).ok());
    CHECK(!PrepareItemRelocate(inventory, client, 7U, 1U).ok());

    // Unknown storage ownership remains fail-closed until Hero/CN/TW evidence
    // proves its owner semantics.
    CHECK(!PrepareItemRelocate(
        inventory, ItemRelocateRequest{0x2404U, 0x0400U}, 8U, 1U).ok());

    return FinishTests("TW2012PlayerItemTransactionTests");
}
