#include "TW2012/Data/WorldSpawnCatalog.h"

#include "TW2012/Data/ShnTable.h"
#include "TW2012/Data/WorldText.h"

#include <algorithm>
#include <unordered_set>

namespace Shine::TW2012::Data {
namespace {

void AddUnresolved(
    std::string_view name,
    std::vector<std::string>& unresolved,
    std::unordered_set<std::string>& seen) {
    if (seen.insert(std::string(name)).second) unresolved.emplace_back(name);
}

const MobRegenGroupDefinition* FindGroup(
    const MapSpawnDefinition& map,
    std::string_view groupIndex) {
    for (const auto& group : map.groups) {
        if (group.groupIndex == groupIndex) return &group;
    }
    return nullptr;
}

Result<std::unordered_map<std::string, std::uint16_t>> LoadMobIds(
    const std::filesystem::path& heroRoot) {
    auto table = LoadShnTable(heroRoot / "MobInfo.shn");
    if (!table.ok()) {
        return Result<std::unordered_map<std::string, std::uint16_t>>::Failure(table.error());
    }

    std::unordered_map<std::string, std::uint16_t> ids;
    ids.reserve(table.value().rows().size());
    for (std::size_t row = 0; row < table.value().rows().size(); ++row) {
        auto id = table.value().unsignedAt(row, "ID");
        auto name = table.value().stringAt(row, "InxName");
        if (!id.ok() || !name.ok()) {
            return Result<std::unordered_map<std::string, std::uint16_t>>::Failure(
                "MobInfo.shn row " + std::to_string(row) + " missing ID/InxName");
        }
        if (id.value() > 0xFFFFU) {
            return Result<std::unordered_map<std::string, std::uint16_t>>::Failure(
                "MobInfo.shn row " + std::to_string(row) + " ID exceeds uint16");
        }
        ids.emplace(std::string(name.value()), static_cast<std::uint16_t>(id.value()));
    }
    return Result<std::unordered_map<std::string, std::uint16_t>>::Success(std::move(ids));
}

}

Result<WorldSpawnCatalog> WorldSpawnCatalog::Load(const std::filesystem::path& heroRoot) {
    auto mobIds = LoadMobIds(heroRoot);
    if (!mobIds.ok()) return Result<WorldSpawnCatalog>::Failure(mobIds.error());

    auto maps = LoadMobRegenDirectory(heroRoot / "MobRegen");
    if (!maps.ok()) return Result<WorldSpawnCatalog>::Failure(maps.error());

    auto npcDoc = LoadWorldText(heroRoot / "World" / "NPC.txt");
    if (!npcDoc.ok()) return Result<WorldSpawnCatalog>::Failure(npcDoc.error());
    auto npcs = BuildNpcSpawns(npcDoc.value());
    if (!npcs.ok()) return Result<WorldSpawnCatalog>::Failure(npcs.error());

    return BuildForTesting(mobIds.value(), std::move(maps).value(), std::move(npcs).value());
}

Result<WorldSpawnCatalog> WorldSpawnCatalog::BuildForTesting(
    const std::unordered_map<std::string, std::uint16_t>& mobIds,
    std::vector<MapSpawnDefinition> maps,
    std::vector<NpcSpawnDefinition> npcs) {
    WorldSpawnCatalog catalog;
    std::unordered_set<std::string> unresolvedSeen;

    for (const auto& map : maps) {
        auto& output = catalog.byMap_[map.mapName];
        for (const auto& mob : map.mobs) {
            const auto* group = FindGroup(map, mob.regenIndex);
            if (!group) continue;

            const auto id = mobIds.find(mob.mobIndex);
            if (id == mobIds.end()) {
                AddUnresolved(mob.mobIndex, catalog.unresolvedNames_, unresolvedSeen);
                continue;
            }

            for (std::uint32_t i = 0; i < mob.mobNum; ++i) {
                output.push_back(WorldVisualSpawn{
                    mob.mobIndex,
                    id->second,
                    map.mapName,
                    group->centerX,
                    group->centerY,
                    group->rangeDegree,
                    WorldVisualSpawnKind::Mob,
                });
                ++catalog.spawnCount_;
            }
        }
    }

    for (const auto& npc : npcs) {
        const auto id = mobIds.find(npc.mobName);
        if (id == mobIds.end()) {
            AddUnresolved(npc.mobName, catalog.unresolvedNames_, unresolvedSeen);
            continue;
        }
        catalog.byMap_[npc.mapName].push_back(WorldVisualSpawn{
            npc.mobName,
            id->second,
            npc.mapName,
            npc.x,
            npc.y,
            npc.direction,
            WorldVisualSpawnKind::Npc,
        });
        ++catalog.spawnCount_;
    }

    std::sort(catalog.unresolvedNames_.begin(), catalog.unresolvedNames_.end());
    return Result<WorldSpawnCatalog>::Success(std::move(catalog));
}

std::span<const WorldVisualSpawn> WorldSpawnCatalog::spawnsForMap(
    std::string_view mapName) const noexcept {
    const auto found = byMap_.find(std::string(mapName));
    if (found == byMap_.end()) return {};
    return found->second;
}

}
