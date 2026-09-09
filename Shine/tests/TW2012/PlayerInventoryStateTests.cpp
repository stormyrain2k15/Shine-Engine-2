#include "TestSupport.h"
#include "Protocol/TW2012/ItemDbPackets.h"
#include "TW2012/Zone/PlayerInventoryState.h"
#include "TW2012/Zone/PlayerItemTransactions.h"

using namespace Shine;
using namespace Shine::Protocol::TW2012;
using namespace Shine::TW2012::Zone;

namespace {

CharacterItemPacketRecord MakeItem(
    std::uint16_t location,
    std::uint64_t key,
    std::uint16_t itemId,
    std::initializer_list<Byte> attributes) {
    CharacterItemPacketRecord item;
    item.location = location;
    item.itemRegistrationNumber = key;
    item.itemId = itemId;
    item.attributes.assign(attributes.begin(), attributes.end());
    item.dataSize = static_cast<std::uint8_t>(12U + item.attributes.size());
    return item;
}

}

int main() {
    PlayerInventoryState state(1U, 25U, 6U);
    CHECK(state.size() == 0U);

    RoutedCharacterItemCommand initial;
    initial.route = ZoneRouteHeader{1U, 25U};
    initial.packetOrder = 0x80U;
    initial.partMark = 0x05U;
    initial.items.push_back(MakeItem(
        0x2400U, 119683771204372992ULL, 1500U,
        {0x00U, 0x00U, 0x00U, 0x00U}));
    initial.items.push_back(MakeItem(
        0x2404U, 119683771205421568ULL, 4500U,
        {0x01U, 0x02U, 0x03U, 0x04U, 0x05U}));

    auto applied = state.Apply(initial);
    CHECK(applied.ok());
    CHECK(state.size() == 2U);

    const auto* first = state.Find(0x2400U);
    CHECK(first != nullptr);
    if (first) {
        CHECK(first->itemRegistrationNumber == 119683771204372992ULL);
        CHECK(first->itemId == 1500U);
        CHECK(first->attributes == ByteVector({0x00U, 0x00U, 0x00U, 0x00U}));
    }

    const auto* weapon = state.Find(0x2404U);
    CHECK(weapon != nullptr);
    if (weapon) {
        CHECK(weapon->itemRegistrationNumber == 119683771205421568ULL);
        CHECK(weapon->itemId == 4500U);
        CHECK(weapon->attributes == ByteVector({0x01U, 0x02U, 0x03U, 0x04U, 0x05U}));
    }

    RoutedCharacterItemCommand update;
    update.route = ZoneRouteHeader{1U, 25U};
    update.packetOrder = 0x81U;
    update.partMark = 0x01U;
    update.items.push_back(MakeItem(
        0x2404U, 0x0123456789ABCDEFULL, 57151U,
        {0xAAU, 0xBBU}));
    applied = state.Apply(update);
    CHECK(applied.ok());
    CHECK(state.size() == 2U);
    weapon = state.Find(0x2404U);
    CHECK(weapon != nullptr);
    if (weapon) {
        CHECK(weapon->itemRegistrationNumber == 0x0123456789ABCDEFULL);
        CHECK(weapon->itemId == 57151U);
        CHECK(weapon->attributes == ByteVector({0xAAU, 0xBBU}));
    }

    RoutedCharacterItemCommand wrongPlayer = update;
    wrongPlayer.route.playerHandle = 2U;
    CHECK(!state.Apply(wrongPlayer).ok());
    RoutedCharacterItemCommand wrongCharacter = update;
    wrongCharacter.route.registrationNumber = 26U;
    CHECK(!state.Apply(wrongCharacter).ok());
    CHECK(state.size() == 2U);

    auto inventoryOwner = state.OwnerForLocation(0x2404U);
    CHECK(inventoryOwner.ok());
    if (inventoryOwner.ok()) CHECK(inventoryOwner.value() == 25U);
    auto accountStorageOwner = state.OwnerForLocation(0x1803U);
    CHECK(accountStorageOwner.ok());
    if (accountStorageOwner.ok()) CHECK(accountStorageOwner.value() == 6U);
    CHECK(!state.OwnerForLocation(0x0400U).ok());

    state.Clear();
    CHECK(state.size() == 0U);
    CHECK(state.Find(0x2400U) == nullptr);

    PlayerInventoryState retail(2U, 26U, 3U);
    RoutedCharacterItemCommand retailItems;
    retailItems.route = ZoneRouteHeader{2U, 26U};
    retailItems.packetOrder = 0x80U;
    retailItems.partMark = 1U;
    retailItems.items.push_back(MakeItem(
        0x2404U, 119700781020744192ULL, 4500U,
        {0x00U, 0x00U, 0x00U, 0x00U}));
    CHECK(retail.Apply(retailItems).ok());

    const ItemRelocateRequest clientMove{0x2404U, 0x1801U};
    auto prepared = PrepareItemRelocate(retail, clientMove, 5U, 1U);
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
        CHECK(EncodeItemDbRelocateRequest(request) == ByteVector({
            0x02U,0x00U,0x1AU,0x00U,0x00U,0x00U,
            0x1AU,0x00U,0x00U,0x00U,
            0x03U,0x00U,0x00U,0x00U,
            0x05U,0x00U,
            0x00U,0x0AU,0x14U,0xE4U,0x39U,0x43U,0xA9U,0x01U,
            0x01U,0x18U,0x04U,0x24U,0x94U,0x11U,
            0x01U,0x00U,0x00U,0x00U,
        }));
    }

    // TW retail success is not a bare ACK. It clears source, paints the
    // destination with itemId + raw SHINE_ITEM_VAR_STRUCT bytes, then sends
    // the captured 0x300C success marker 0x0241.
    auto clientCommit = BuildItemRelocateClientCommitFrames(
        0x2404U, 0x1801U, 4500U, ByteVector{0xAAU, 0xBBU, 0xCCU});
    CHECK(clientCommit.ok());
    if (clientCommit.ok()) {
        CHECK(clientCommit.value()[0].opcode == 0x3001U);
        CHECK(clientCommit.value()[0].payload == ByteVector({
            0x01U,0x18U,0x04U,0x24U,0xFFU,0xFFU}));
        CHECK(clientCommit.value()[1].opcode == 0x3001U);
        CHECK(clientCommit.value()[1].payload == ByteVector({
            0x04U,0x24U,0x01U,0x18U,0x94U,0x11U,0xAAU,0xBBU,0xCCU}));
        CHECK(clientCommit.value()[2].opcode == 0x300CU);
        CHECK(clientCommit.value()[2].payload == ByteVector({0x41U,0x02U}));
    }
    CHECK(!BuildItemRelocateClientCommitFrames(
        0x2404U, 0x2404U, 4500U, ByteVector{}).ok());

    CHECK(!PrepareItemRelocate(
        retail, ItemRelocateRequest{0x2405U, 0x1801U}, 6U, 0U).ok());

    auto destination = retailItems;
    destination.items.front() = MakeItem(
        0x1801U, 0x0123456789ABCDEFULL, 1750U,
        {0x00U, 0x00U, 0x00U, 0x00U});
    CHECK(retail.Apply(destination).ok());
    CHECK(!PrepareItemRelocate(retail, clientMove, 7U, 1U).ok());
    CHECK(!PrepareItemRelocate(
        retail, ItemRelocateRequest{0x2404U, 0x0400U}, 8U, 1U).ok());

    return FinishTests("TW2012PlayerInventoryStateTests");
}
