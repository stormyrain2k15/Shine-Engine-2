#include "TestSupport.h"
#include "TW2012/Data/ZoneContentCatalog.h"

#include <unordered_map>
#include <utility>

using namespace Shine::TW2012::Data;

namespace {

WorldVisualSpawn Npc(
    std::string name,
    std::string map,
    std::string role,
    std::string argument) {
    WorldVisualSpawn spawn;
    spawn.sourceName = std::move(name);
    spawn.mapName = std::move(map);
    spawn.kind = WorldVisualSpawnKind::Npc;
    spawn.npcMenu = true;
    spawn.npcRole = std::move(role);
    spawn.npcRoleArg0 = std::move(argument);
    return spawn;
}

WorldVisualSpawn Mob(std::string name, std::string map) {
    WorldVisualSpawn spawn;
    spawn.sourceName = std::move(name);
    spawn.mapName = std::move(map);
    spawn.kind = WorldVisualSpawnKind::Mob;
    return spawn;
}

NpcCommerceNpc Commerce(std::string name, std::uint16_t itemId, std::string symbol) {
    NpcCommerceNpc npc;
    npc.name = std::move(name);
    npc.tables.push_back(NpcCommerceTable{
        0U,
        {NpcCommerceEntry{0U, itemId, 0U, 0U, std::move(symbol)}}});
    return npc;
}

}

int main() {
    std::vector<std::string> ownedMaps{"RouN", "RouN2", "Empty"};

    std::unordered_map<std::string, std::vector<WorldVisualSpawn>> spawns;
    spawns["RouN"] = {
        Npc("RouSkillRubi", "RouN", "Merchant", "Skill"),
        Npc("RouGate", "RouN", "Gate", "GateRou"),
        Npc("LegacyNpc", "RouN", "Merchant", "LegacyUnsupported"),
    };
    spawns["RouN2"] = {Mob("Slime", "RouN2")};
    spawns["Eld"] = {Npc("EldMerchant", "Eld", "Merchant", "Item")};

    std::unordered_map<std::string, std::vector<NpcLinkDefinition>> links;
    links["GateRou"] = {
        NpcLinkDefinition{"GateRou", "RouN2", "RouN2", 1U, 2U, 3, 1U, 255U, false},
        NpcLinkDefinition{"GateRou", "Eld", "Eld", 4U, 5U, 6, 1U, 255U, false},
    };
    links["Unused"] = {
        NpcLinkDefinition{"Unused", "Eld", "Eld", 0U, 0U, 0, 0U, 0U, false},
    };

    std::unordered_map<std::string, NpcCommerceNpc> commerce;
    commerce.emplace("RouSkillRubi", Commerce("RouSkillRubi", 4700U, "TripleHit01"));
    commerce.emplace("LegacyNpc", Commerce("LegacyNpc", 9999U, "LegacyItem"));
    commerce.emplace("EldMerchant", Commerce("EldMerchant", 3500U, "Potion"));

    auto catalog = ZoneContentCatalog::BuildForTesting(
        std::move(ownedMaps),
        std::move(spawns),
        std::move(links),
        std::move(commerce));
    CHECK(catalog.ok());
    if (!catalog.ok()) return FinishTests("TW2012ZoneContentCatalogTests");

    CHECK(catalog.value().mapCount() == 3U);
    CHECK(catalog.value().populatedMapCount() == 2U);
    CHECK(catalog.value().spawnCount() == 4U);
    CHECK(catalog.value().commerceNpcCount() == 1U);
    CHECK(catalog.value().linkArgumentCount() == 1U);
    CHECK(catalog.value().linkCount() == 2U);

    CHECK(catalog.value().ownsMap("RouN"));
    CHECK(catalog.value().ownsMap("Empty"));
    CHECK(catalog.value().spawnsForMap("Empty").empty());
    CHECK(!catalog.value().ownsMap("Eld"));
    CHECK(catalog.value().spawnsForMap("Eld").empty());

    CHECK(catalog.value().findCommerce("RouSkillRubi") != nullptr);
    CHECK(catalog.value().findCommerce("LegacyNpc") == nullptr);
    CHECK(catalog.value().findCommerce("EldMerchant") == nullptr);

    const auto gateLinks = catalog.value().linksForArgument("GateRou");
    CHECK(gateLinks.size() == 2U);
    if (gateLinks.size() == 2U) {
        CHECK(gateLinks[0].sameZone);
        CHECK(gateLinks[0].link.mapClient == "RouN2");
        CHECK(!gateLinks[1].sameZone);
        CHECK(gateLinks[1].link.mapClient == "Eld");
    }
    CHECK(catalog.value().linksForArgument("Unused").empty());

    auto duplicate = ZoneContentCatalog::BuildForTesting(
        {"RouN", "RouN"}, {}, {}, {});
    CHECK(!duplicate.ok());

    return FinishTests("TW2012ZoneContentCatalogTests");
}
