#pragma once

#include "Common/Result.h"
#include "TW2012/Data/SpawnData.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Shine::TW2012::Data {

enum class WorldVisualSpawnKind : std::uint8_t {
    Mob,
    Npc,
};

struct WorldVisualSpawn {
    std::string sourceName;
    std::uint16_t mobId{};
    std::string mapName;
    std::uint32_t x{};
    std::uint32_t y{};
    std::int32_t sourceDirection{};
    WorldVisualSpawnKind kind{WorldVisualSpawnKind::Mob};
};

class WorldSpawnCatalog {
public:
    [[nodiscard]] static Result<WorldSpawnCatalog> Load(
        const std::filesystem::path& heroRoot);

    [[nodiscard]] static Result<WorldSpawnCatalog> BuildForTesting(
        const std::unordered_map<std::string, std::uint16_t>& mobIds,
        std::vector<MapSpawnDefinition> maps,
        std::vector<NpcSpawnDefinition> npcs);

    [[nodiscard]] std::span<const WorldVisualSpawn> spawnsForMap(
        std::string_view mapName) const noexcept;
    [[nodiscard]] const std::vector<std::string>& unresolvedNames() const noexcept {
        return unresolvedNames_;
    }
    [[nodiscard]] std::size_t mapCount() const noexcept { return byMap_.size(); }
    [[nodiscard]] std::size_t spawnCount() const noexcept { return spawnCount_; }

private:
    std::unordered_map<std::string, std::vector<WorldVisualSpawn>> byMap_;
    std::vector<std::string> unresolvedNames_;
    std::size_t spawnCount_{};
};

}
