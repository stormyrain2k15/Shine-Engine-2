#include "TestSupport.h"
#include "TW2012/Data/NpcCommerceCatalog.h"

#include <unordered_map>

using namespace Shine::TW2012::Data;

int main() {
    std::unordered_map<std::string, std::vector<std::uint16_t>> itemIds{
        {"SwordA", {100U}},
        {"SwordB", {101U}},
        {"SkillBookA", {4700U}},
        {"Ambiguous", {5U, 6U}},
    };
    std::unordered_map<std::string, std::string> files{
        {"James", R"(
#Table	Tab00
#ColumnType	BYTE	String[33]	String[33]	String[33]	String[33]	String[33]	String[33]
#ColumnName	Rec	Column00	Column01	Column02	Column03	Column04	Column05
#Record	0	SwordA	-	SwordB	Missing	-	Ambiguous
#Record	1	-	SkillBookA	-	-	-	-
#Table	Tab02
#ColumnType	BYTE	String[33]	String[33]	String[33]	String[33]	String[33]	String[33]
#ColumnName	Rec	Column00	Column01	Column02	Column03	Column04	Column05
#Record	0	SwordB	-	-	-	-	-
#End
)"},
    };

    auto catalog = NpcCommerceCatalog::BuildForTesting(std::move(itemIds), std::move(files));
    CHECK(catalog.ok());
    if (catalog.ok()) {
        CHECK(catalog.value().npcCount() == 1U);
        CHECK(catalog.value().entryCount() == 4U);
        CHECK(catalog.value().unresolvedCount() == 2U);
        const auto* james = catalog.value().find("James");
        CHECK(james != nullptr);
        if (james) {
            CHECK(james->tables.size() == 2U);
            CHECK(james->tables[0].tab == 0U);
            CHECK(james->tables[0].entries.size() == 3U);
            // Original Zone increments the packet slot for every Column00..05
            // cell, including '-' holes. The slot resets for each TabNN.
            CHECK(james->tables[0].entries[0].slot == 0U);
            CHECK(james->tables[0].entries[0].itemId == 100U);
            CHECK(james->tables[0].entries[1].slot == 2U);
            CHECK(james->tables[0].entries[1].itemId == 101U);
            CHECK(james->tables[0].entries[2].slot == 7U);
            CHECK(james->tables[0].entries[2].itemId == 4700U);
            CHECK(james->tables[1].tab == 2U);
            CHECK(james->tables[1].entries.size() == 1U);
            CHECK(james->tables[1].entries[0].slot == 0U);
            CHECK(james->unresolved.size() == 2U);
            CHECK(james->unresolved[0].slot == 3U);
            CHECK(james->unresolved[0].symbol == "Missing");
            CHECK(james->unresolved[1].slot == 5U);
            CHECK(james->unresolved[1].symbol == "Ambiguous");
        }
    }

    return FinishTests("TW2012NpcCommerceCatalogTests");
}
