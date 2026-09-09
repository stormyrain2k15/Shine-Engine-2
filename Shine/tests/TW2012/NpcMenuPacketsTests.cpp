#include "TestSupport.h"
#include "Protocol/TW2012/NpcMenuPackets.h"
#include "Protocol/TW2012/ZonePackets.h"

using namespace Shine;
using namespace Shine::Protocol::TW2012;

int main() {
    {
        const ByteVector ack{1U};
        auto parsed = ParseNpcMenuOpenAck(ack);
        CHECK(parsed.ok());
        if (parsed.ok()) CHECK(parsed.value() == 1U);
    }
    {
        const ByteVector empty{};
        CHECK(!ParseNpcMenuOpenAck(empty).ok());
        const ByteVector longAck{1U, 0U};
        CHECK(!ParseNpcMenuOpenAck(longAck).ok());
    }

    const std::vector<NpcShopMenuEntry> entries{
        {0U, 4700U},
        {0U, 4701U},
        {2U, 4715U},
    };
    auto skill = BuildNpcShopTableFrame(NpcShopKind::Skill, 0x0137U, entries);
    CHECK(skill.ok());
    if (skill.ok()) {
        CHECK(skill.value().opcode == 0x3C0AU);
        CHECK(skill.value().payload.size() == 13U);
        CHECK(skill.value().payload[0] == 3U && skill.value().payload[1] == 0U);
        CHECK(skill.value().payload[2] == 0x37U && skill.value().payload[3] == 0x01U);
        CHECK(skill.value().payload[4] == 0U);
        CHECK(skill.value().payload[5] == 0x5CU && skill.value().payload[6] == 0x12U); // 4700
        CHECK(skill.value().payload[7] == 0U);
        CHECK(skill.value().payload[8] == 0x5DU && skill.value().payload[9] == 0x12U); // 4701
        CHECK(skill.value().payload[10] == 2U);
        CHECK(skill.value().payload[11] == 0x6BU && skill.value().payload[12] == 0x12U); // 4715
    }

    auto weapon = BuildNpcShopTableFrame(NpcShopKind::Weapon, 0x0100U, {});
    CHECK(weapon.ok());
    if (weapon.ok()) CHECK(weapon.value().opcode == 0x3C09U);
    auto item = BuildNpcShopTableFrame(NpcShopKind::Item, 0x0100U, {});
    CHECK(item.ok());
    if (item.ok()) CHECK(item.value().opcode == 0x3C0BU);

    // TW retail 2026-09-08 capture: StoreManager dialog ACK is followed by
    // four NC_MENU_OPENSTORAGE_CMD frames, in page order 3,0,1,2. Keep the
    // 13-byte packed wire payload exact; semantic names for the leading
    // eight zero bytes are deliberately not guessed yet.
    const auto storage = BuildNpcStorageOpenFrames();
    CHECK(storage.size() == 4U);
    const std::uint8_t expectedPages[] = {3U, 0U, 1U, 2U};
    for (std::size_t i = 0; i < storage.size(); ++i) {
        CHECK(storage[i].opcode == 0x3C08U);
        CHECK(storage[i].payload.size() == 13U);
        for (std::size_t j = 0; j < 8U; ++j) CHECK(storage[i].payload[j] == 0U);
        CHECK(storage[i].payload[8] == 0x10U);
        CHECK(storage[i].payload[9] == expectedPages[i]);
        CHECK(storage[i].payload[10] == 0U);
        CHECK(storage[i].payload[11] == 0U);
        CHECK(storage[i].payload[12] == 0U);
    }

    // The same long capture gives exact plaintext layouts for the high-volume
    // item and non-AbState skill requests. These are intentionally tested from
    // raw retail payloads rather than synthetic values.
    {
        const ByteVector payload{0xB1U, 0x0DU, 0x32U, 0x00U, 0x00U, 0x00U};
        auto parsed = ParseItemBuyRequest(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().itemId == 0x0DB1U);
            CHECK(parsed.value().quantity == 50U);
        }
        CHECK(!ParseItemBuyRequest(ByteVector{0xB1U, 0x0DU}).ok());
    }
    {
        auto parsed = ParseItemPickRequest(ByteVector{0x41U, 0x00U});
        CHECK(parsed.ok());
        if (parsed.ok()) CHECK(parsed.value().groundHandle == 0x0041U);
    }
    {
        auto parsed = ParseItemRelocateRequest(ByteVector{0x0AU, 0x24U, 0x00U, 0x18U});
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().sourceCell == 0x240AU);
            CHECK(parsed.value().destinationCell == 0x1800U);
        }
    }
    {
        auto parsed = ParseItemEquipRequest(ByteVector{0x0CU});
        CHECK(parsed.ok());
        if (parsed.ok()) CHECK(parsed.value().slot == 0x0CU);
    }
    {
        auto parsed = ParseItemUseRequest(ByteVector{0x03U, 0x09U});
        CHECK(parsed.ok());
        if (parsed.ok()) CHECK(parsed.value().cell == 0x0903U);
    }
    {
        auto parsed = ParseSkillObjectCastRequest(ByteVector{0x77U, 0x0CU, 0x24U, 0x50U});
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().skillId == 0x0C77U);
            CHECK(parsed.value().targetHandle == 0x5024U);
        }
    }
    {
        const ByteVector payload{0x3DU, 0x0DU, 0x54U, 0x15U, 0x00U, 0x00U,
                                 0x33U, 0x16U, 0x00U, 0x00U};
        auto parsed = ParseSkillFieldCastRequest(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().skillId == 0x0D3DU);
            CHECK(parsed.value().x == 0x00001554U);
            CHECK(parsed.value().y == 0x00001633U);
        }
    }
    {
        const auto ack = BuildSkillCastSuccessAck();
        CHECK(ack.opcode == 0x2435U);
        CHECK(ack.payload.empty());

        const auto objectStart = BuildSkillObjectHitStartFrame(0x0C77U, 0x5024U, 0x0037U);
        CHECK(objectStart.opcode == 0x244EU);
        CHECK(objectStart.payload == ByteVector({0x77U, 0x0CU, 0x24U, 0x50U, 0x37U, 0x00U}));

        const auto fieldStart = BuildSkillFieldHitStartFrame(
            0x0D3DU, 0x00001554U, 0x00001633U, 0x0048U);
        CHECK(fieldStart.opcode == 0x2450U);
        CHECK(fieldStart.payload == ByteVector({
            0x3DU, 0x0DU, 0x54U, 0x15U, 0x00U, 0x00U,
            0x33U, 0x16U, 0x00U, 0x00U, 0x48U, 0x00U}));

        const auto cooldown = BuildSkillCooldownFrame(0x0C77U, 0U);
        CHECK(cooldown.opcode == 0x4821U);
        CHECK(cooldown.payload == ByteVector({0x77U, 0x0CU, 0x00U, 0x00U, 0x00U, 0x00U}));
    }
    {
        const ByteVector payload{
            0x03U,
            0x01U, 0x00U, 0x00U, 0x00U,
            0x29U, 0x27U, 0x05U, 0x06U, 0x00U, 0x00U, 0x00U, 0x00U};
        auto parsed = ParseAuctionRegisterGoodRequest(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().inventorySlot == 3U);
            CHECK(parsed.value().quantity == 1U);
            CHECK(parsed.value().price == 101001001ULL);
        }
        CHECK(!ParseAuctionRegisterGoodRequest(ByteVector(12U, 0U)).ok());
    }

    return FinishTests("TW2012NpcMenuPacketsTests");
}
