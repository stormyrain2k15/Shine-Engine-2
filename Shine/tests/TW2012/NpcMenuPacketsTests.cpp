#include "TestSupport.h"
#include "Protocol/TW2012/NpcMenuPackets.h"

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

    return FinishTests("TW2012NpcMenuPacketsTests");
}
