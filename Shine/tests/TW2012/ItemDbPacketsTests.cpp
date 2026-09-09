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
            0x03U, 0x18U, 0x0DU, 0x24U, 0xDCU, 0x05U,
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
        auto successDecoded = DecodeItemDbRelocateSuccessAck(success.payload);
        CHECK(successDecoded.ok());
        if (successDecoded.ok()) {
            CHECK(successDecoded.value().route.playerHandle == 0x1234U);
            CHECK(successDecoded.value().route.registrationNumber == 25U);
            CHECK(successDecoded.value().lockIndex == 0x0042U);
        }
        CHECK(!DecodeItemDbRelocateSuccessAck(ByteVector(7U, 0U)).ok());

        const auto failure = BuildItemDbRelocateFailureAck(route, 0x0247U, 0x0042U);
        CHECK(failure.opcode == 0x342AU);
        CHECK(failure.payload == ByteVector({
            0x34U, 0x12U, 0x19U, 0x00U, 0x00U, 0x00U,
            0x47U, 0x02U, 0x42U, 0x00U}));
        auto failureDecoded = DecodeItemDbRelocateFailureAck(failure.payload);
        CHECK(failureDecoded.ok());
        if (failureDecoded.ok()) {
            CHECK(failureDecoded.value().route.playerHandle == 0x1234U);
            CHECK(failureDecoded.value().route.registrationNumber == 25U);
            CHECK(failureDecoded.value().error == 0x0247U);
            CHECK(failureDecoded.value().lockIndex == 0x0042U);
        }
        CHECK(!DecodeItemDbRelocateFailureAck(ByteVector(9U, 0U)).ok());

        auto correlatedSuccess = ValidateItemDbRelocateReply(request, success);
        CHECK(correlatedSuccess.ok());
        if (correlatedSuccess.ok()) {
            CHECK(correlatedSuccess.value().success);
            CHECK(correlatedSuccess.value().error == 0U);
        }

        auto correlatedFailure = ValidateItemDbRelocateReply(request, failure);
        CHECK(correlatedFailure.ok());
        if (correlatedFailure.ok()) {
            CHECK(!correlatedFailure.value().success);
            CHECK(correlatedFailure.value().error == 0x0247U);
        }

        auto wrongPlayer = BuildItemDbRelocateSuccessAck(
            ZoneRouteHeader{0x1235U, 25U}, 0x0042U);
        CHECK(!ValidateItemDbRelocateReply(request, wrongPlayer).ok());
        auto wrongCharacter = BuildItemDbRelocateSuccessAck(
            ZoneRouteHeader{0x1234U, 26U}, 0x0042U);
        CHECK(!ValidateItemDbRelocateReply(request, wrongCharacter).ok());
        auto wrongLock = BuildItemDbRelocateSuccessAck(route, 0x0043U);
        CHECK(!ValidateItemDbRelocateReply(request, wrongLock).ok());
        CHECK(!ValidateItemDbRelocateReply(
            request,
            Protocol::Frame{kItemDbRelocateSuccessAck.wire, ByteVector(7U, 0U)}).ok());
        CHECK(!ValidateItemDbRelocateReply(
            request,
            Protocol::Frame{0xFFFFU, {}}).ok());
    }

    {
        // Literal TW retail 0x3444 observed in the long capture:
        // route + page + userReg(u32) + openType.
        const ZoneRouteHeader retailRoute{2U, 26U};
        const ItemDbOpenStorageRequest request{retailRoute, 1U, 3U, 0U};
        const ByteVector expected{
            0x02U, 0x00U, 0x1AU, 0x00U, 0x00U, 0x00U,
            0x01U, 0x03U, 0x00U, 0x00U, 0x00U, 0x00U,
        };
        CHECK(EncodeItemDbOpenStorageRequest(request) == expected);
        auto parsed = DecodeItemDbOpenStorageRequest(expected);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().route.playerHandle == 2U);
            CHECK(parsed.value().route.registrationNumber == 26U);
            CHECK(parsed.value().page == 1U);
            CHECK(parsed.value().userRegistrationNumber == 3U);
            CHECK(parsed.value().openType == 0U);
        }
        CHECK(!DecodeItemDbOpenStorageRequest(ByteVector(expected.begin(), expected.end() - 1)).ok());

        const auto failure = BuildItemDbOpenStorageFailureAck(route, 0x0245U);
        CHECK(failure.opcode == 0x3445U);
        CHECK(failure.payload == ByteVector({
            0x34U, 0x12U, 0x19U, 0x00U, 0x00U, 0x00U, 0x45U, 0x02U}));
    }

    {
        // Exact 212-byte routed 0x102E captured from retail Character->WM->Zone.
        const ByteVector payload{
            0x01U,0x00U,0x19U,0x00U,0x00U,0x00U,0x80U,0x05U,0x05U,0x20U,0x00U,0x24U,0x00U,0x0AU,0x04U,0x7CU,
            0xC1U,0x33U,0xA9U,0x01U,0xDCU,0x05U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,
            0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x20U,0x01U,0x24U,0x00U,0x0AU,0x08U,
            0x7CU,0xC1U,0x33U,0xA9U,0x01U,0xDDU,0x05U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,
            0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x20U,0x02U,0x24U,0x00U,0x0AU,
            0x0CU,0x7CU,0xC1U,0x33U,0xA9U,0x01U,0xDEU,0x05U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,
            0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x14U,0x03U,0x24U,0x00U,
            0x0AU,0x10U,0x7CU,0xC1U,0x33U,0xA9U,0x01U,0xB3U,0xB3U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,
            0x00U,0x50U,0x04U,0x24U,0x00U,0x0AU,0x14U,0x7CU,0xC1U,0x33U,0xA9U,0x01U,0x94U,0x11U,0x00U,0x00U,
            0x00U,0x00U,0x00U,0x00U,0x00U,0xFFU,0xFFU,0x00U,0x00U,0x00U,0x00U,0xFFU,0xFFU,0x00U,0x00U,0x00U,
            0x00U,0xFFU,0xFFU,0x00U,0x00U,0x00U,0x00U,0xFFU,0xFFU,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,
            0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0xFFU,0xFFU,0xFFU,0xFFU,0xFFU,0xFFU,
            0xFFU,0xFFU,0xFFU,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,0x00U,
            0x00U,0x00U,0x58U,0x17U,
        };

        auto parsed = DecodeRoutedCharacterItemCommand(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().route.playerHandle == 1U);
            CHECK(parsed.value().route.registrationNumber == 25U);
            CHECK(parsed.value().packetOrder == 0x80U);
            CHECK(parsed.value().partMark == 0x05U);
            CHECK(parsed.value().items.size() == 5U);
            CHECK(parsed.value().items[0].dataSize == 0x20U);
            CHECK(parsed.value().items[0].location == 0x2400U);
            CHECK(parsed.value().items[0].itemRegistrationNumber == 119683771204372992ULL);
            CHECK(parsed.value().items[0].itemId == 1500U);
            CHECK(parsed.value().items[0].attributes.size() == 20U);
            CHECK(parsed.value().items[1].location == 0x2401U);
            CHECK(parsed.value().items[1].itemId == 1501U);
            CHECK(parsed.value().items[2].location == 0x2402U);
            CHECK(parsed.value().items[2].itemId == 1502U);
            CHECK(parsed.value().items[3].dataSize == 0x14U);
            CHECK(parsed.value().items[3].location == 0x2403U);
            CHECK(parsed.value().items[3].itemId == 46003U);
            CHECK(parsed.value().items[3].attributes.size() == 8U);
            CHECK(parsed.value().items[4].dataSize == 0x50U);
            CHECK(parsed.value().items[4].location == 0x2404U);
            CHECK(parsed.value().items[4].itemRegistrationNumber == 119683771205421568ULL);
            CHECK(parsed.value().items[4].itemId == 4500U);
            CHECK(parsed.value().items[4].attributes.size() == 68U);
            CHECK(parsed.value().trailingBytes == ByteVector({0x58U, 0x17U}));
            CHECK(EncodeRoutedCharacterItemCommand(parsed.value()) == payload);
        }

        auto truncated = payload;
        truncated.resize(41U);
        CHECK(!DecodeRoutedCharacterItemCommand(truncated).ok());
    }

    return FinishTests("TW2012ItemDbPacketsTests");
}
