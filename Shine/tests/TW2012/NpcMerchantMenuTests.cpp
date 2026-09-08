#include "TestSupport.h"
#include "TW2012/Data/NpcCommerceCatalog.h"
#include "TW2012/Zone/NpcMerchantMenu.h"

#include <unordered_map>

using namespace Shine;
using namespace Shine::TW2012::Data;
using namespace Shine::TW2012::Zone;

int main() {
    auto catalog = NpcCommerceCatalog::BuildForTesting(
        {{"TripleHit01", {4700U}}, {"TripleHit02", {4701U}}, {"Potion", {3500U}}},
        {
            {"RouSkillRubi", R"(
#Table	Tab00
#ColumnType	BYTE	String[33]	String[33]	String[33]	String[33]	String[33]	String[33]
#ColumnName	Rec	Column00	Column01	Column02	Column03	Column04	Column05
#Record	0	TripleHit01	TripleHit02	-	-	-	-
#End
)"},
            {"RouSoulMctJulia", R"(
#Table	Tab00
#ColumnType	BYTE	String[33]	String[33]	String[33]	String[33]	String[33]	String[33]
#ColumnName	Rec	Column00	Column01	Column02	Column03	Column04	Column05
#Record	0	Potion	-	-	-	-	-
#End
)"},
        });
    CHECK(catalog.ok());
    if (!catalog.ok()) return FinishTests("TW2012NpcMerchantMenuTests");

    const auto* rubi = catalog.value().find("RouSkillRubi");
    const auto* julia = catalog.value().find("RouSoulMctJulia");
    CHECK(rubi != nullptr);
    CHECK(julia != nullptr);
    if (!rubi || !julia) return FinishTests("TW2012NpcMerchantMenuTests");

    auto skill = BuildNpcMerchantMenuFrame(
        PendingNpcInteraction{0x0137U, 31U, "RouSkillRubi", "Merchant", "Skill"},
        *rubi);
    CHECK(skill.ok());
    if (skill.ok()) {
        CHECK(skill.value().opcode == 0x3C0AU);
        CHECK(skill.value().payload.size() == 10U);
        CHECK(skill.value().payload[0] == 2U && skill.value().payload[1] == 0U);
        CHECK(skill.value().payload[2] == 0x37U && skill.value().payload[3] == 0x01U);
        CHECK(skill.value().payload[4] == 0U);
        CHECK(skill.value().payload[5] == 0x5CU && skill.value().payload[6] == 0x12U);
        CHECK(skill.value().payload[7] == 1U);
        CHECK(skill.value().payload[8] == 0x5DU && skill.value().payload[9] == 0x12U);
    }

    auto item = BuildNpcMerchantMenuFrame(
        PendingNpcInteraction{0x0138U, 29U, "RouSoulMctJulia", "Merchant", "Item"},
        *julia);
    CHECK(item.ok());
    if (item.ok()) CHECK(item.value().opcode == 0x3C0BU);

    auto wrongRole = BuildNpcMerchantMenuFrame(
        PendingNpcInteraction{1U, 1U, "RouSkillRubi", "QuestNpc", "Skill"},
        *rubi);
    CHECK(!wrongRole.ok());

    auto wrongNpc = BuildNpcMerchantMenuFrame(
        PendingNpcInteraction{1U, 1U, "RouSkillRubi", "Merchant", "Skill"},
        *julia);
    CHECK(!wrongNpc.ok());

    auto unsupported = BuildNpcMerchantMenuFrame(
        PendingNpcInteraction{1U, 1U, "RouSkillRubi", "Merchant", "Unknown"},
        *rubi);
    CHECK(!unsupported.ok());

    return FinishTests("TW2012NpcMerchantMenuTests");
}
