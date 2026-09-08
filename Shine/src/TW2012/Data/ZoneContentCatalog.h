#pragma once

#include "Common/Result.h"
#include "TW2012/Data/NpcCommerceCatalog.h"
#include "TW2012/Data/WorldSpawnCatalog.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Shine::TW2012::Data {

struct ZoneLinkDestination {
    NpcLinkDefinition link;
    bool sameZone{};
};

class ZoneContentCatalog {
public:
    [[nodiscard]] static Result<ZoneContentCatalog> Load(
        const std::filesystem::path& heroRoot,
        const std::filesystem::path& fieldPath,
        std::string_view nationColumn,
        std::uint16_t zoneId);

    [[nodiscard]] static Result<ZoneContentCatalog> BuildForTesting(
        std::vector<std::string> ownedMapNames,
        std::unordered_map<std::string, std::vector<WorldVisualSpawn>> spawnsByMap,
        std::unordered_map<std::string, std::vector<NpcLinkDefinition>> linksByArgument,
        std::unordered_map<std::string, NpcCommerceNpc> commerceByNpc);

    [[nodiscard]] bool ownsMap(std::string_view mapName) const noexcept;
    [[nodiscard]] std::span<const WorldVisualSpawn> spawnsForMap(std::string_view mapName) const noexcept;
    [[nodiscard]] std::span<const ZoneLinkDestination> linksForArgument(std::string_view argument) const noexcept;
    [[nodiscard]] const NpcCommerceNpc* findCommerce(std::string_view npcName) const noexcept;
    [[nodiscard]] const std::vector<std::string>& mapNames() const noexcept { return mapNames_; }
    [[nodiscard]] std::size_t mapCount() const noexcept { return mapNames_.size(); }
    [[nodiscard]] std::size_t populatedMapCount() const noexcept { return populatedMapCount_; }
    [[nodiscard]] std::size_t spawnCount() const noexcept { return spawnCount_; }
    [[nodiscard]] std::size_t commerceNpcCount() const noexcept { return commerceByNpc_.size(); }
    [[nodiscard]] std::size_t linkArgumentCount() const noexcept { return linksByArgument_.size(); }
    [[nodiscard]] std::size_t linkCount() const noexcept { return linkCount_; }

private:
    std::vector<std::string> mapNames_;
    std::unordered_set<std::string> ownedMaps_;
    std::unordered_map<std::string, std::vector<WorldVisualSpawn>> spawnsByMap_;
    std::unordered_map<std::string, std::vector<ZoneLinkDestination>> linksByArgument_;
    std::unordered_map<std::string, NpcCommerceNpc> commerceByNpc_;
    std::size_t populatedMapCount_{};
    std::size_t spawnCount_{};
    std::size_t linkCount_{};
};

}
