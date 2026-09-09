#include "TestSupport.h"
#include "TW2012/Zone/PlayerInventoryState.h"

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

    // Later Character item chunks update authoritative identity by packed slot.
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

    // A routed command for another player/character may never contaminate this state.
    RoutedCharacterItemCommand wrongPlayer = update;
    wrongPlayer.route.playerHandle = 2U;
    CHECK(!state.Apply(wrongPlayer).ok());
    RoutedCharacterItemCommand wrongCharacter = update;
    wrongCharacter.route.registrationNumber = 26U;
    CHECK(!state.Apply(wrongCharacter).ok());
    CHECK(state.size() == 2U);

    // Retail capture proves type 9 inventory belongs to charReg and type 6
    // account storage belongs to userReg. Other storage types stay unclassified
    // until their owner semantics are proven independently.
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

    return FinishTests("TW2012PlayerInventoryStateTests");
}
