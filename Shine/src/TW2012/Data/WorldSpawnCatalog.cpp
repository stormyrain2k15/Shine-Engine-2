#include "TW2012/Data/WorldSpawnCatalog.h"

#include "TW2012/Data/ShnTable.h"
#include "TW2012/Data/WorldText.h"

#include <algorithm>
#include <limits>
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

Result<std::unordered_map<std::string, MobPresentationInfo>> LoadMobPresentationInfo(
    const std::filesystem::path& heroRoot) {
    auto client = LoadShnTable(heroRoot / "MobInfo.shn");
    if (!client.ok()) {
        return Result<std::unordered_map<std::string, MobPresentationInfo>>::Failure(client.error());
    }
    auto server = LoadShnTable(heroRoot / "MobInfoServer.shn");
    if (!server.ok()) {
        return Result<std::unordered_map<std::string, MobPresentationInfo>>::Failure(server.error());
    }

    std::unordered_map<std::string, std::uint32_t> maxSpByName;
    maxSpByName.reserve(server.value().rows().size());
    for (std::size_t row = 0; row < server.value().rows().size(); ++row) {
        auto name = server.value().stringAt(row, "InxName");
        auto maxSp = server.value().unsignedAt(row, "MaxSP");
        if (!name.ok() || !maxSp.ok()) {
            return Result<std::unordered_map<std::string, MobPresentationInfo>>::Failure(
                "MobInfoServer.shn row " + std::to_string(row) + " missing InxName/MaxSP");
        }
        if (maxSp.value() > std::numeric_limits<std::uint32_t>::max()) {
            return Result<std::unordered_map<std::string, MobPresentationInfo>>::Failure(
                "MobInfoServer.shn row " + std::to_string(row) + " MaxSP exceeds uint32");
        }
        maxSpByName.emplace(std::string(name.value()), static_cast<std::uint32_t>(maxSp.value()));
    }

    std::unordered_map<std::string, MobPresentationInfo> info;
    info.reserve(client.value().rows().size());
    for (std::size_t row = 0; row < client.value().rows().size(); ++row) {
        auto id = client.value().unsignedAt(row, "ID");
        auto name = client.value().stringAt(row, "InxName");
        auto level = client.value().unsignedAt(row, "Level");
        auto maxHp = client.value().unsignedAt(row, "MaxHP");
        if (!id.ok() || !name.ok() || !level.ok() || !maxHp.ok()) {
            return Result<std::unordered_map<std::string, MobPresentationInfo>>::Failure(
                "MobInfo.shn row " + std::to_string(row) + " missing ID/InxName/Level/MaxHP");
        }
        if (id.value() > std::numeric_limits<std::uint16_t>::max()) {
            return Result<std::unordered_map<std::string, MobPresentationInfo>>::Failure(
                "MobInfo.shn row " + std::to_string(row) + " ID exceeds uint16");
        }
        if (level.value() > std::numeric_limits<std::uint8_t>::max()) {
            return Result<std::unordered_map<std::string, MobPresentationInfo>>::Failure(
                "MobInfo.shn row " + std::to_string(row) + " Level exceeds uint8");
        }
        if (maxHp.value() > std::numeric_limits<std::uint32_t>::max()) {
            return Result<std::unordered_map<std::string, MobPresentationInfo>>::Failure(
                "MobInfo.shn row " + std::to_string(row) + " MaxHP exceeds uint32");
        }

        const auto maxSp = maxSpByName.find(std::string(name.value()));
        if (maxSp == maxSpByName.end()) {
            return Result<std::unordered_map<std::string, MobPresentationInfo>>::Failure(
                "MobInfoServer.shn missing InxName: " + std::string(name.value()));
        }
        info.emplace(std::string(name.value()), MobPresentationInfo{
            static_cast<std::uint16_t>(id.value()),
            static_cast<std::uint8_t>(level.value()),
            static_cast<std::uint32_t>(maxHp.value()),
            maxSp->second,
        });
    }
    return Result<std::unordered_map<std::string, MobPresentationInfo>>::Success(std::move(info));
}

}

Result<WorldSpawnCatalog> WorldSpawnCatalog::Load(const std::filesystem::path& heroRoot) {
    auto mobInfo = LoadMobPresentationInfo(heroRoot);
    if (!mobInfo.ok()) return Result<WorldSpawnCatalog>::Failure(mobInfo.error());

    auto maps = LoadMobRegenDirectory(heroRoot / "MobRegen");
    if (!maps.ok()) return Result<WorldSpawnCatalog>::Failure(maps.error());

    auto npcDoc = LoadWorldText(heroRoot / "World" / "NPC.txt");
    if (!npcDoc.ok()) return Result<WorldSpawnCatalog>::Failure(npcDoc.error());
    auto npcs = BuildNpcSpawns(npcDoc.value());
    if (!npcs.ok()) return Result<WorldSpawnCatalog>::Failure(npcs.error());
    auto links = BuildNpcLinks(npcDoc.value());
    if (!links.ok()) return Result<WorldSpawnCatalog>::Failure(links.error());

    return BuildForTesting(
        mobInfo.value(), std::move(maps).value(), std::move(npcs).value(), std::move(links).value());
}

Result<WorldSpawnCatalog> WorldSpawnCatalog::BuildForTesting(
    const std::unordered_map<std::string, MobPresentationInfo>& mobInfo,
    std::vector<MapSpawnDefinition> maps,
    std::vector<NpcSpawnDefinition> npcs,
    std::vector<NpcLinkDefinition> links) {
    WorldSpawnCatalog catalog;
    std::unordered_set<std::string> unresolvedSeen;

    for (const auto& map : maps) {
        auto& output = catalog.byMap_[map.mapName];
        for (const auto& mob : map.mobs) {
            const auto* group = FindGroup(map, mob.regenIndex);
            if (!group) continue;

            const auto info = mobInfo.find(mob.mobIndex);
            if (info == mobInfo.end()) {
                AddUnresolved(mob.mobIndex, catalog.unresolvedNames_, unresolvedSeen);
                continue;
            }

            for (std::uint32_t i = 0; i < mob.mobNum; ++i) {
                output.push_back(WorldVisualSpawn{
                    mob.mobIndex,
                    info->second.id,
                    map.mapName,
                    group->centerX,
                    group->centerY,
                    group->rangeDegree,
                    WorldVisualSpawnKind::Mob,
                    info->second.level,
                    info->second.maxHp,
                    info->second.maxSp,
                });
                ++catalog.spawnCount_;
            }
        }
    }

    for (const auto& npc : npcs) {
        const auto info = mobInfo.find(npc.mobName);
        if (info == mobInfo.end()) {
            AddUnresolved(npc.mobName, catalog.unresolvedNames_, unresolvedSeen);
            continue;
        }
        catalog.byMap_[npc.mapName].push_back(WorldVisualSpawn{
            npc.mobName,
            info->second.id,
            npc.mapName,
            npc.x,
            npc.y,
            npc.direction,
            WorldVisualSpawnKind::Npc,
            info->second.level,
            info->second.maxHp,
            info->second.maxSp,
            npc.npcMenu,
            npc.role,
            npc.roleArg0,
        });
        ++catalog.spawnCount_;
    }

    for (auto& link : links) {
        catalog.linksByArgument_[link.argument].push_back(std::move(link));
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

std::span<const NpcLinkDefinition> WorldSpawnCatalog::linksForArgument(
    std::string_view argument) const noexcept {
    const auto found = linksByArgument_.find(std::string(argument));
    if (found == linksByArgument_.end()) return {};
    return found->second;
}

}
