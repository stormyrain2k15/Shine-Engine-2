#pragma once

#include "Common/Result.h"
#include "TW2012/Data/WorldText.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace Shine::TW2012::Data {

struct MobRegenGroupDefinition {
    std::string groupIndex;
    bool family{};
    std::uint32_t centerX{};
    std::uint32_t centerY{};
    std::uint32_t width{};
    std::uint32_t height{};
    std::int32_t rangeDegree{};
};

struct MobRegenDefinition {
    std::string regenIndex;
    std::string mobIndex;
    std::uint8_t mobNum{};
    std::uint8_t killNum{};
    std::int32_t regStandard{};
    std::int32_t regMin{};
    std::int32_t regMax{};
    std::array<std::int32_t, 5> regDelta{};
    std::array<std::int32_t, 4> regSec{};
};

struct MapSpawnDefinition {
    std::string mapName;
    std::string sourcePath;
    std::vector<MobRegenGroupDefinition> groups;
    std::vector<MobRegenDefinition> mobs;
};

struct NpcSpawnDefinition {
    std::string mobName;
    std::string mapName;
    std::uint32_t x{};
    std::uint32_t y{};
    std::int16_t direction{};
    bool npcMenu{};
    std::string role;
    std::string roleArg0;
};

struct NpcLinkDefinition {
    std::string argument;
    std::string mapServer;
    std::string mapClient;
    std::uint32_t x{};
    std::uint32_t y{};
    std::int16_t direction{};
    std::uint16_t levelFrom{};
    std::uint16_t levelTo{};
    bool party{};
};

[[nodiscard]] Result<MapSpawnDefinition> BuildMapSpawnDefinition(
    std::string mapName,
    std::string sourcePath,
    const WorldTextDocument& document);

[[nodiscard]] Result<std::vector<MapSpawnDefinition>> LoadMobRegenDirectory(
    const std::filesystem::path& root);

[[nodiscard]] Result<std::vector<NpcSpawnDefinition>> BuildNpcSpawns(
    const WorldTextDocument& document);

[[nodiscard]] Result<std::vector<NpcLinkDefinition>> BuildNpcLinks(
    const WorldTextDocument& document);

}
