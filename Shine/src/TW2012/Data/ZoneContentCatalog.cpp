#include "TW2012/Data/ZoneContentCatalog.h"

#include "TW2012/Data/ZoneOwnershipCatalog.h"

#include <unordered_set>
#include <utility>

namespace Shine::TW2012::Data {
namespace {

bool IsSupportedMerchantArgument(std::string_view argument) {
    return argument == "Weapon" || argument == "Skill" || argument == "Item";
}

void CollectNpcDependencies(
    const WorldVisualSpawn& spawn,
    std::unordered_set<std::string>& npcNames,
    std::unordered_set<std::string>& linkArguments) {
    if (spawn.kind != WorldVisualSpawnKind::Npc) return;
    if (spawn.npcRole == "Merchant") {
        if (IsSupportedMerchantArgument(spawn.npcRoleArg0)) npcNames.insert(spawn.sourceName);
        return;
    }
    if (!spawn.npcRoleArg0.empty() && spawn.npcRoleArg0 != "-") {
        linkArguments.insert(spawn.npcRoleArg0);
    }
}

}

Result<ZoneContentCatalog> ZoneContentCatalog::Load(
    const std::filesystem::path& heroRoot,
    const std::filesystem::path& fieldPath,
    std::string_view nationColumn,
    std::uint16_t zoneId) {
    auto ownership = ZoneOwnershipCatalog::Load(fieldPath, nationColumn, zoneId);
    if (!ownership.ok()) return Result<ZoneContentCatalog>::Failure(ownership.error());

    auto world = WorldSpawnCatalog::Load(heroRoot);
    if (!world.ok()) return Result<ZoneContentCatalog>::Failure(world.error());

    auto commerce = NpcCommerceCatalog::Load(heroRoot);
    if (!commerce.ok()) return Result<ZoneContentCatalog>::Failure(commerce.error());

    auto ownedMapNames = ownership.value().expandedMapNames();
    std::unordered_map<std::string, std::vector<WorldVisualSpawn>> spawnsByMap;
    std::unordered_set<std::string> neededNpcNames;
    std::unordered_set<std::string> neededLinkArguments;

    for (const auto& mapName : ownedMapNames) {
        const auto spawns = world.value().spawnsForMap(mapName);
        auto& copied = spawnsByMap[mapName];
        copied.assign(spawns.begin(), spawns.end());
        for (const auto& spawn : copied) {
            CollectNpcDependencies(spawn, neededNpcNames, neededLinkArguments);
        }
    }

    std::unordered_map<std::string, std::vector<NpcLinkDefinition>> linksByArgument;
    for (const auto& argument : neededLinkArguments) {
        const auto links = world.value().linksForArgument(argument);
        if (!links.empty()) {
            linksByArgument.emplace(argument, std::vector<NpcLinkDefinition>(links.begin(), links.end()));
        }
    }

    std::unordered_map<std::string, NpcCommerceNpc> commerceByNpc;
    for (const auto& npcName : neededNpcNames) {
        if (const auto* npc = commerce.value().find(npcName)) {
            commerceByNpc.emplace(npcName, *npc);
        }
    }

    return BuildForTesting(
        std::move(ownedMapNames),
        std::move(spawnsByMap),
        std::move(linksByArgument),
        std::move(commerceByNpc));
}

Result<ZoneContentCatalog> ZoneContentCatalog::BuildForTesting(
    std::vector<std::string> ownedMapNames,
    std::unordered_map<std::string, std::vector<WorldVisualSpawn>> spawnsByMap,
    std::unordered_map<std::string, std::vector<NpcLinkDefinition>> linksByArgument,
    std::unordered_map<std::string, NpcCommerceNpc> commerceByNpc) {
    ZoneContentCatalog catalog;
    catalog.mapNames_.reserve(ownedMapNames.size());
    catalog.ownedMaps_.reserve(ownedMapNames.size());

    for (auto& mapName : ownedMapNames) {
        if (mapName.empty()) {
            return Result<ZoneContentCatalog>::Failure("Zone content contains an empty owned map name");
        }
        if (!catalog.ownedMaps_.insert(mapName).second) {
            return Result<ZoneContentCatalog>::Failure("Zone content contains duplicate owned map: " + mapName);
        }
        catalog.mapNames_.push_back(std::move(mapName));
    }

    std::unordered_set<std::string> neededNpcNames;
    std::unordered_set<std::string> neededLinkArguments;
    for (const auto& mapName : catalog.mapNames_) {
        auto& output = catalog.spawnsByMap_[mapName];
        const auto source = spawnsByMap.find(mapName);
        if (source == spawnsByMap.end()) continue;

        output = std::move(source->second);
        if (!output.empty()) ++catalog.populatedMapCount_;
        catalog.spawnCount_ += output.size();
        for (const auto& spawn : output) {
            CollectNpcDependencies(spawn, neededNpcNames, neededLinkArguments);
        }
    }

    for (const auto& npcName : neededNpcNames) {
        const auto source = commerceByNpc.find(npcName);
        if (source != commerceByNpc.end()) {
            catalog.commerceByNpc_.emplace(npcName, std::move(source->second));
        }
    }

    for (const auto& argument : neededLinkArguments) {
        const auto source = linksByArgument.find(argument);
        if (source == linksByArgument.end()) continue;
        auto& output = catalog.linksByArgument_[argument];
        output.reserve(source->second.size());
        for (auto& link : source->second) {
            const bool sameZone = catalog.ownedMaps_.contains(link.mapClient);
            output.push_back(ZoneLinkDestination{std::move(link), sameZone});
            ++catalog.linkCount_;
        }
    }

    return Result<ZoneContentCatalog>::Success(std::move(catalog));
}

bool ZoneContentCatalog::ownsMap(std::string_view mapName) const noexcept {
    return ownedMaps_.contains(std::string(mapName));
}

std::span<const WorldVisualSpawn> ZoneContentCatalog::spawnsForMap(std::string_view mapName) const noexcept {
    const auto found = spawnsByMap_.find(std::string(mapName));
    if (found == spawnsByMap_.end()) return {};
    return found->second;
}

std::span<const ZoneLinkDestination> ZoneContentCatalog::linksForArgument(std::string_view argument) const noexcept {
    const auto found = linksByArgument_.find(std::string(argument));
    if (found == linksByArgument_.end()) return {};
    return found->second;
}

const NpcCommerceNpc* ZoneContentCatalog::findCommerce(std::string_view npcName) const noexcept {
    const auto found = commerceByNpc_.find(std::string(npcName));
    return found == commerceByNpc_.end() ? nullptr : &found->second;
}

}
