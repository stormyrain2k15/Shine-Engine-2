#include "TestSupport.h"
#include "TW2012/Data/ZoneOwnershipCatalog.h"

#include <algorithm>

using namespace Shine::TW2012::Data;

int main() {
    const char* field = R"(
#Table	FieldList
#ColumnType	String[13]	String[4]	String[4]	BYTE	String[32]	BYTE	BYTE
#ColumnName	MapIDClient	SubFrom	SubTo	Serial	MapName	Fiesta	Hero
#Record	RouN	-	-	109	Roumen	0	0
#Record	GuildT04	0	2	67	Guild	0	0
#Record	Job2_Dn01	00	02	76	Job	0	0
#Record	Eld	-	-	8	Elderine	1	1
#End
)";

    auto catalog = ZoneOwnershipCatalog::ParseForTesting(field, "Fiesta", 0U);
    CHECK(catalog.ok());
    if (catalog.ok()) {
        CHECK(catalog.value().maps().size() == 3U);
        CHECK(catalog.value().maps()[0].mapIdClient == "RouN");
        CHECK(catalog.value().maps()[0].serial == 109U);
        CHECK(catalog.value().maps()[0].sourceOrder == 0U);
        CHECK(catalog.value().maps()[1].sourceOrder == 1U);
        CHECK(catalog.value().owns("RouN"));
        CHECK(catalog.value().owns("GuildT040"));
        CHECK(catalog.value().owns("GuildT042"));
        CHECK(!catalog.value().owns("GuildT043"));
        CHECK(catalog.value().owns("Job2_Dn0100"));
        CHECK(catalog.value().owns("Job2_Dn0102"));
        CHECK(!catalog.value().owns("Eld"));

        const auto expanded = catalog.value().expandedMapNames();
        CHECK(expanded.size() == 7U);
        CHECK(expanded[0] == "RouN");
        CHECK(expanded[1] == "GuildT040");
        CHECK(expanded[3] == "GuildT042");
        CHECK(expanded[4] == "Job2_Dn0100");
        CHECK(expanded[6] == "Job2_Dn0102");
    }

    return FinishTests("TW2012ZoneOwnershipCatalogTests");
}
