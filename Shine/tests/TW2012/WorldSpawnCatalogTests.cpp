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
#RecordIn	ShineNPC	MapLinkGate	RouN	6473	10507	11	0	Gate	GateRou1
#RecordIn	LinkTable	GateRou1	RouCos02	RouCos02	17418	13832	80	1	120	1
#RecordIn	LinkTable	GateRou1	RouCos02_1	RouCos02_1	17418	13832	80	1	120	1
)";

    auto npcDoc = ParseWorldText(npcText);
    CHECK(npcDoc.ok());
    auto npcs = npcDoc.ok()
        ? BuildNpcSpawns(npcDoc.value())
        : Shine::Result<std::vector<NpcSpawnDefinition>>::Failure("parse failed");
    auto links = npcDoc.ok()
        ? BuildNpcLinks(npcDoc.value())
        : Shine::Result<std::vector<NpcLinkDefinition>>::Failure("parse failed");
    CHECK(npcs.ok());
    CHECK(links.ok());
    if (npcs.ok()) {
        CHECK(npcs.value().size() == 2U);
        CHECK(npcs.value()[0].mobName == "RouSmithJames");
        CHECK(npcs.value()[0].direction == -59);
        CHECK(npcs.value()[0].npcMenu);
        CHECK(npcs.value()[0].role == "Merchant");
        CHECK(npcs.value()[0].roleArg0 == "Weapon");
        CHECK(npcs.value()[1].mobName == "MapLinkGate");
        CHECK(!npcs.value()[1].npcMenu);
        CHECK(npcs.value()[1].role == "Gate");
        CHECK(npcs.value()[1].roleArg0 == "GateRou1");
    }
    if (links.ok()) {
        CHECK(links.value().size() == 2U);
        CHECK(links.value()[0].argument == "GateRou1");
        CHECK(links.value()[0].mapServer == "RouCos02");
        CHECK(links.value()[0].mapClient == "RouCos02");
        CHECK(links.value()[0].x == 17418U);
        CHECK(links.value()[0].y == 13832U);
        CHECK(links.value()[0].direction == 80);
        CHECK(links.value()[0].levelFrom == 1U);
        CHECK(links.value()[0].levelTo == 120U);
        CHECK(links.value()[0].party);
        CHECK(links.value()[1].mapServer == "RouCos02_1");
    }

    if (mapSpawn.ok() && npcs.ok() && links.ok()) {
        std::unordered_map<std::string, MobPresentationInfo> mobInfo{
            {"GuardMihael00", MobPresentationInfo{77U, 11U, 444U, 55U}},
            {"RouSmithJames", MobPresentationInfo{88U, 20U, 3000U, 200U}},
            {"MapLinkGate", MobPresentationInfo{99U, 1U, 1U, 0U}},
        };
        std::vector<MapSpawnDefinition> maps;
        maps.push_back(std::move(mapSpawn).value());
        auto catalog = WorldSpawnCatalog::BuildForTesting(
            mobInfo, std::move(maps), std::move(npcs).value(), std::move(links).value());
        CHECK(catalog.ok());
        if (catalog.ok()) {
            const auto spawns = catalog.value().spawnsForMap("RouN");
            CHECK(spawns.size() == 4U);
            CHECK(spawns[0].mobId == 77U);
            CHECK(spawns[0].x == 6310U);
            CHECK(spawns[0].y == 10341U);
            CHECK(spawns[0].kind == WorldVisualSpawnKind::Mob);
            CHECK(spawns[0].level == 11U);
            CHECK(spawns[0].maxHp == 444U);
            CHECK(spawns[0].maxSp == 55U);
            CHECK(spawns[1].mobId == 77U);
            CHECK(spawns[2].mobId == 88U);
            CHECK(spawns[2].x == 5606U);
            CHECK(spawns[2].y == 8852U);
            CHECK(spawns[2].kind == WorldVisualSpawnKind::Npc);
            CHECK(spawns[2].npcMenu);
            CHECK(spawns[2].npcRole == "Merchant");
            CHECK(spawns[2].npcRoleArg0 == "Weapon");
            CHECK(spawns[3].mobId == 99U);
            CHECK(spawns[3].npcRole == "Gate");
            CHECK(spawns[3].npcRoleArg0 == "GateRou1");

            const auto gateLinks = catalog.value().linksForArgument("GateRou1");
            CHECK(gateLinks.size() == 2U);
            CHECK(gateLinks[0].mapServer == "RouCos02");
            CHECK(gateLinks[1].mapServer == "RouCos02_1");
            CHECK(catalog.value().unresolvedNames().empty());
        }

        mobInfo.erase("GuardMihael00");
        std::vector<MapSpawnDefinition> unresolvedMaps;
        auto secondRegen = ParseWorldText(regenText);
        CHECK(secondRegen.ok());
        if (secondRegen.ok()) {
            auto secondMap = BuildMapSpawnDefinition("RouN", "RouN.txt", secondRegen.value());
            CHECK(secondMap.ok());
            if (secondMap.ok()) unresolvedMaps.push_back(std::move(secondMap).value());
        }
        auto unresolvedCatalog = WorldSpawnCatalog::BuildForTesting(
            mobInfo, std::move(unresolvedMaps), {}, {});
        CHECK(unresolvedCatalog.ok());
        if (unresolvedCatalog.ok()) {
            CHECK(unresolvedCatalog.value().spawnsForMap("RouN").empty());
            CHECK(unresolvedCatalog.value().unresolvedNames().size() == 1U);
            CHECK(unresolvedCatalog.value().unresolvedNames()[0] == "GuardMihael00");
        }
    }

    return FinishTests("TW2012WorldSpawnCatalogTests");
}
