#include "TestSupport.h"
#include "TW2012/Data/SpawnData.h"
#include "TW2012/Data/WorldSpawnCatalog.h"
#include "TW2012/Data/WorldText.h"

#include <unordered_map>

using namespace Shine::TW2012::Data;

int main() {
    const char* regenText = R"(
#Table	MobRegenGroup
#ColumnType	INDEX	STRING[1]	DWRD	DWRD	DWRD	DWRD	DWRD
#ColumnName	GroupIndex	IsFamily	CenterX	CenterY	Width	Height	RangeDegree
#Record	RouNGuard01	N	6310	10341	0	0	13
#Table	MobRegen
#ColumnType	INDEX	STRING[33]	BYTE	BYTE	DWRD	DWRD	DWRD	DWRD	DWRD	DWRD	DWRD	DWRD	DWRD	DWRD	DWRD	DWRD
#ColumnName	RegenIndex	MobIndex	MobNum	KillNum	RegStandard	RegMin	RegMax	RegDelta0	RegSec0	RegDelta1	RegSec1	RegDelta2	RegSec2	RegDelta3	RegSec3	RegDelta4
#Record	RouNGuard01	GuardMihael00	2	0	8	5	11	-3	5	-2	7	3	9	4	11	0
#End
)";

    auto regenDoc = ParseWorldText(regenText);
    CHECK(regenDoc.ok());
    auto mapSpawn = regenDoc.ok()
        ? BuildMapSpawnDefinition("RouN", "RouN.txt", regenDoc.value())
        : Shine::Result<MapSpawnDefinition>::Failure("parse failed");
    CHECK(mapSpawn.ok());
    if (mapSpawn.ok()) {
        CHECK(mapSpawn.value().groups.size() == 1U);
        CHECK(mapSpawn.value().mobs.size() == 1U);
        CHECK(mapSpawn.value().groups[0].centerX == 6310U);
        CHECK(mapSpawn.value().mobs[0].mobNum == 2U);
    }

    const char* npcText = R"(
#Table	ShineNPC
#ColumnType	STRING[33]	STRING[20]	DWRD	DWRD	WORD	BYTE	INDEX	INDEX
#ColumnName	MobName	Map	Coord-X	Coord-Y	Direct	NPCMenu	Role	RoleArg0
#Table	LinkTable
#ColumnType	Index	String[33]	String[33]	DWRD	DWRD	WORD	WORD	WORD	BYTE
#ColumnName	argument	MapServer	MapClient	Coord-X	Coord-Y	Direct	LevelFrom	LevelTo	Party
#RecordIn	ShineNPC	RouSmithJames	RouN	5606	8852	-59	1	Merchant	Weapon
)";

    auto npcDoc = ParseWorldText(npcText);
    CHECK(npcDoc.ok());
    auto npcs = npcDoc.ok()
        ? BuildNpcSpawns(npcDoc.value())
        : Shine::Result<std::vector<NpcSpawnDefinition>>::Failure("parse failed");
    CHECK(npcs.ok());
    if (npcs.ok()) {
        CHECK(npcs.value().size() == 1U);
        CHECK(npcs.value()[0].mobName == "RouSmithJames");
        CHECK(npcs.value()[0].direction == -59);
    }

    if (mapSpawn.ok() && npcs.ok()) {
        std::unordered_map<std::string, std::uint16_t> mobIds{
            {"GuardMihael00", 77U},
            {"RouSmithJames", 88U},
        };
        std::vector<MapSpawnDefinition> maps;
        maps.push_back(std::move(mapSpawn).value());
        auto catalog = WorldSpawnCatalog::BuildForTesting(
            mobIds, std::move(maps), std::move(npcs).value());
        CHECK(catalog.ok());
        if (catalog.ok()) {
            const auto spawns = catalog.value().spawnsForMap("RouN");
            CHECK(spawns.size() == 3U);
            CHECK(spawns[0].mobId == 77U);
            CHECK(spawns[0].x == 6310U);
            CHECK(spawns[0].y == 10341U);
            CHECK(spawns[0].kind == WorldVisualSpawnKind::Mob);
            CHECK(spawns[1].mobId == 77U);
            CHECK(spawns[2].mobId == 88U);
            CHECK(spawns[2].x == 5606U);
            CHECK(spawns[2].y == 8852U);
            CHECK(spawns[2].kind == WorldVisualSpawnKind::Npc);
            CHECK(catalog.value().unresolvedNames().empty());
        }

        mobIds.erase("GuardMihael00");
        std::vector<MapSpawnDefinition> unresolvedMaps;
        auto secondRegen = ParseWorldText(regenText);
        CHECK(secondRegen.ok());
        if (secondRegen.ok()) {
            auto secondMap = BuildMapSpawnDefinition("RouN", "RouN.txt", secondRegen.value());
            CHECK(secondMap.ok());
            if (secondMap.ok()) unresolvedMaps.push_back(std::move(secondMap).value());
        }
        auto unresolvedCatalog = WorldSpawnCatalog::BuildForTesting(
            mobIds, std::move(unresolvedMaps), {});
        CHECK(unresolvedCatalog.ok());
        if (unresolvedCatalog.ok()) {
            CHECK(unresolvedCatalog.value().spawnsForMap("RouN").empty());
            CHECK(unresolvedCatalog.value().unresolvedNames().size() == 1U);
            CHECK(unresolvedCatalog.value().unresolvedNames()[0] == "GuardMihael00");
        }
    }

    return FinishTests("TW2012WorldSpawnCatalogTests");
}
