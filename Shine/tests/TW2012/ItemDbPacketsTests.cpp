#include "TestSupport.h"
#include "Protocol/TW2012/ItemDbPackets.h"

using namespace Shine;
using namespace Shine::Protocol::TW2012;

int main() {
    const ZoneRouteHeader route{0x1234U, 25U};

    {
        ItemDbRelocateRequest request;
        request.route = route;
        request.ownerA = 25U;
        request.ownerB = 25U;
        request.lockIndex = 0x0042U;
        request.itemRegistrationNumber = 0x0123456789ABCDEFULL;
        request.newLocation = 0x1803U;
        request.inventoryFrom = 0x240DU;
        request.fromItemId = 0x05DCU;
        request.fromItemLot = 7U;

        const ByteVector expected{
            0x34U, 0x12U, 0x19U, 0x00U, 0x00U, 0x00U,
            0x19U, 0x00U, 0x00U, 0x00U,
            0x19U, 0x00U, 0x00U, 0x00U,
            0x42U, 0x00U,
            0xEFU, 0xCDU, 0xABU, 0x89U, 0x67U, 0x45U, 0x23U, 0x01U,
            0x03U, 0x18U,
            0x0DU, 0x24U,
            0xDCU, 0x05U,
            0x07U, 0x00U, 0x00U, 0x00U,
        };
        CHECK(EncodeItemDbRelocateRequest(request) == expected);
        auto parsed = DecodeItemDbRelocateRequest(expected);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().route.playerHandle == 0x1234U);
            CHECK(parsed.value().route.registrationNumber == 25U);
            CHECK(parsed.value().ownerA == 25U);
            CHECK(parsed.value().ownerB == 25U);
            CHECK(parsed.value().lockIndex == 0x0042U);
            CHECK(parsed.value().itemRegistrationNumber == 0x0123456789ABCDEFULL);
            CHECK(parsed.value().newLocation == 0x1803U);
            CHECK(parsed.value().inventoryFrom == 0x240DU);
            CHECK(parsed.value().fromItemId == 0x05DCU);
            CHECK(parsed.value().fromItemLot == 7U);
        }
        CHECK(!DecodeItemDbRelocateRequest(ByteVector(expected.begin(), expected.end() - 1)).ok());

        CHECK(ItemStorageType(0x1803U) == 6U);
        CHECK(ItemStorageSlot(0x1803U) == 3U);
        CHECK(ItemStorageType(0x240DU) == 9U);
        CHECK(ItemStorageSlot(0x240DU) == 13U);
        CHECK(PackItemStorage(6U, 3U) == 0x1803U);
        CHECK(PackItemStorage(9U, 13U) == 0x240DU);

        const auto success = BuildItemDbRelocateSuccessAck(route, 0x0042U);
        CHECK(success.opcode == 0x3429U);
        CHECK(success.payload == ByteVector({
            0x34U, 0x12U, 0x19U, 0x00U, 0x00U, 0x00U, 0x42U, 0x00U}));

        const auto failure = BuildItemDbRelocateFailureAck(route, 0x0247U, 0x0042U);
        CHECK(failure.opcode == 0x342AU);
        CHECK(failure.payload == ByteVector({
            0x34U, 0x12U, 0x19U, 0x00U, 0x00U, 0x00U,
            0x47U, 0x02U, 0x42U, 0x00U}));
    }

    {
        const ItemDbOpenStorageRequest request{route, 3U, 6U};
        const ByteVector expected{
            0x34U, 0x12U, 0x19U, 0x00U, 0x00U, 0x00U,
            0x03U,
            0x06U, 0x00U, 0x00U, 0x00U,
        };
        CHECK(EncodeItemDbOpenStorageRequest(request) == expected);
        auto parsed = DecodeItemDbOpenStorageRequest(expected);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().route.playerHandle == 0x1234U);
            CHECK(parsed.value().route.registrationNumber == 25U);
            CHECK(parsed.value().page == 3U);
            CHECK(parsed.value().userRegistrationNumber == 6U);
        }
        CHECK(!DecodeItemDbOpenStorageRequest(ByteVector(expected.begin(), expected.end() - 1)).ok());

        const auto failure = BuildItemDbOpenStorageFailureAck(route, 0x0245U);
        CHECK(failure.opcode == 0x3445U);
        CHECK(failure.payload == ByteVector({
            0x34U, 0x12U, 0x19U, 0x00U, 0x00U, 0x00U, 0x45U, 0x02U}));
    }

    {
        // Exact prefix from the captured routed 0x102E NC_CHAR_ZONE_ITEM_CMD.
        // The packed records remain opaque here because each record's data-size
        // depends on SHINE_ITEM_ATTRIBUTE type; the command header is exact.
        const ByteVector payload{
            0x01U, 0x00U, 0x19U, 0x00U, 0x00U, 0x00U,
            0x80U, 0x05U, 0x05U,
            0x20U, 0x00U, 0x24U, 0x00U, 0x0AU, 0x04U, 0x7CU,
            0xC1U, 0x33U, 0xA9U, 0x01U, 0xDCU, 0x05U,
            0x58U, 0x17U,
        };
        auto parsed = DecodeRoutedCharacterItemCommand(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().route.playerHandle == 1U);
            CHECK(parsed.value().route.registrationNumber == 25U);
            CHECK(parsed.value().packetOrder == 0x80U);
            CHECK(parsed.value().partMark == 0x05U);
            CHECK(parsed.value().itemCount == 5U);
            CHECK(parsed.value().packedItems == ByteVector({
                0x20U, 0x00U, 0x24U, 0x00U, 0x0AU, 0x04U, 0x7CU,
                0xC1U, 0x33U, 0xA9U, 0x01U, 0xDCU, 0x05U}));
            CHECK(parsed.value().trailingBytes == ByteVector({0x58U, 0x17U}));
            CHECK(EncodeRoutedCharacterItemCommand(parsed.value()) == payload);
        }
        CHECK(!DecodeRoutedCharacterItemCommand(ByteVector(8U, 0U)).ok());
    }

    return FinishTests("TW2012ItemDbPacketsTests");
}
