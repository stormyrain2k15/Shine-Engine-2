#include "TW2012/Data/SpawnData.h"

#include <algorithm>
#include <charconv>
#include <limits>
#include <system_error>

namespace Shine::TW2012::Data {
namespace {

Result<std::string_view> Cell(const WorldTable& table, const WorldRow& row, std::string_view column) {
    const auto index = table.columnIndex(column);
    if (!index) return Result<std::string_view>::Failure("World column not found: " + std::string(column));
    if (*index >= row.values.size()) {
        return Result<std::string_view>::Failure("World row does not contain column: " + std::string(column));
    }
    return Result<std::string_view>::Success(row.values[*index]);
}

std::string_view Trim(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t' || value.front() == '\r')) value.remove_prefix(1);
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' || value.back() == '\r')) value.remove_suffix(1);
    return value;
}

Result<std::uint32_t> ParseU32(std::string_view text, std::string_view field, std::size_t line) {
    text = Trim(text);
    std::uint32_t value{};
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) {
        return Result<std::uint32_t>::Failure(
            "World text line " + std::to_string(line) + " invalid uint32 in " + std::string(field));
    }
    return Result<std::uint32_t>::Success(value);
}

Result<std::int32_t> ParseI32(std::string_view text, std::string_view field, std::size_t line) {
    text = Trim(text);
    std::int32_t value{};
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) {
        return Result<std::int32_t>::Failure(
            "World text line " + std::to_string(line) + " invalid int32 in " + std::string(field));
    }
    return Result<std::int32_t>::Success(value);
}

Result<std::uint8_t> ParseU8(std::string_view text, std::string_view field, std::size_t line) {
    auto parsed = ParseU32(text, field, line);
    if (!parsed.ok()) return Result<std::uint8_t>::Failure(parsed.error());
    if (parsed.value() > std::numeric_limits<std::uint8_t>::max()) {
        return Result<std::uint8_t>::Failure(
            "World text line " + std::to_string(line) + " value exceeds uint8 in " + std::string(field));
    }
    return Result<std::uint8_t>::Success(static_cast<std::uint8_t>(parsed.value()));
}

Result<std::uint16_t> ParseU16(std::string_view text, std::string_view field, std::size_t line) {
    auto parsed = ParseU32(text, field, line);
    if (!parsed.ok()) return Result<std::uint16_t>::Failure(parsed.error());
    if (parsed.value() > std::numeric_limits<std::uint16_t>::max()) {
        return Result<std::uint16_t>::Failure(
            "World text line " + std::to_string(line) + " value exceeds uint16 in " + std::string(field));
    }
    return Result<std::uint16_t>::Success(static_cast<std::uint16_t>(parsed.value()));
}

Result<std::int16_t> ParseI16(std::string_view text, std::string_view field, std::size_t line) {
    auto parsed = ParseI32(text, field, line);
    if (!parsed.ok()) return Result<std::int16_t>::Failure(parsed.error());
    if (parsed.value() < std::numeric_limits<std::int16_t>::min() ||
        parsed.value() > std::numeric_limits<std::int16_t>::max()) {
        return Result<std::int16_t>::Failure(
            "World text line " + std::to_string(line) + " value exceeds int16 in " + std::string(field));
    }
    return Result<std::int16_t>::Success(static_cast<std::int16_t>(parsed.value()));
}

Result<bool> ParseFamily(std::string_view text, std::size_t line) {
    text = Trim(text);
    if (text == "Y" || text == "y" || text == "1") return Result<bool>::Success(true);
    if (text == "N" || text == "n" || text == "0") return Result<bool>::Success(false);
    return Result<bool>::Failure(
        "World text line " + std::to_string(line) + " invalid IsFamily value: " + std::string(text));
}

Result<std::vector<MobRegenGroupDefinition>> BuildGroups(const WorldTable& table) {
    std::vector<MobRegenGroupDefinition> groups;
    groups.reserve(table.rows.size());

    for (const auto& row : table.rows) {
        auto groupIndex = Cell(table, row, "GroupIndex");
        auto familyText = Cell(table, row, "IsFamily");
        auto centerXText = Cell(table, row, "CenterX");
        auto centerYText = Cell(table, row, "CenterY");
        auto widthText = Cell(table, row, "Width");
        auto heightText = Cell(table, row, "Height");
        auto rangeText = Cell(table, row, "RangeDegree");
        if (!groupIndex.ok() || !familyText.ok() || !centerXText.ok() || !centerYText.ok() ||
            !widthText.ok() || !heightText.ok() || !rangeText.ok()) {
            return Result<std::vector<MobRegenGroupDefinition>>::Failure(
                "MobRegenGroup line " + std::to_string(row.line) + " is missing a required column");
        }

        auto family = ParseFamily(familyText.value(), row.line);
        auto centerX = ParseU32(centerXText.value(), "CenterX", row.line);
        auto centerY = ParseU32(centerYText.value(), "CenterY", row.line);
        auto width = ParseU32(widthText.value(), "Width", row.line);
        auto height = ParseU32(heightText.value(), "Height", row.line);
        auto range = ParseI32(rangeText.value(), "RangeDegree", row.line);
        if (!family.ok() || !centerX.ok() || !centerY.ok() || !width.ok() || !height.ok() || !range.ok()) {
            return Result<std::vector<MobRegenGroupDefinition>>::Failure(
                "MobRegenGroup line " + std::to_string(row.line) + " has an invalid value");
        }

        groups.push_back(MobRegenGroupDefinition{
            std::string(groupIndex.value()),
            family.value(),
            centerX.value(),
            centerY.value(),
            width.value(),
            height.value(),
            range.value(),
        });
    }

    return Result<std::vector<MobRegenGroupDefinition>>::Success(std::move(groups));
}

Result<std::vector<MobRegenDefinition>> BuildMobs(const WorldTable& table) {
    std::vector<MobRegenDefinition> mobs;
    mobs.reserve(table.rows.size());

    for (const auto& row : table.rows) {
        auto regenIndex = Cell(table, row, "RegenIndex");
        auto mobIndex = Cell(table, row, "MobIndex");
        auto mobNumText = Cell(table, row, "MobNum");
        auto killNumText = Cell(table, row, "KillNum");
        auto standardText = Cell(table, row, "RegStandard");
        auto minText = Cell(table, row, "RegMin");
        auto maxText = Cell(table, row, "RegMax");
        if (!regenIndex.ok() || !mobIndex.ok() || !mobNumText.ok() || !killNumText.ok() ||
            !standardText.ok() || !minText.ok() || !maxText.ok()) {
            return Result<std::vector<MobRegenDefinition>>::Failure(
                "MobRegen line " + std::to_string(row.line) + " is missing a required core column");
        }

        auto mobNum = ParseU8(mobNumText.value(), "MobNum", row.line);
        auto killNum = ParseU8(killNumText.value(), "KillNum", row.line);
        auto standard = ParseI32(standardText.value(), "RegStandard", row.line);
        auto minimum = ParseI32(minText.value(), "RegMin", row.line);
        auto maximum = ParseI32(maxText.value(), "RegMax", row.line);
        if (!mobNum.ok() || !killNum.ok() || !standard.ok() || !minimum.ok() || !maximum.ok()) {
            return Result<std::vector<MobRegenDefinition>>::Failure(
                "MobRegen line " + std::to_string(row.line) + " has an invalid core value");
        }

        MobRegenDefinition definition;
        definition.regenIndex = std::string(regenIndex.value());
        definition.mobIndex = std::string(mobIndex.value());
        definition.mobNum = mobNum.value();
        definition.killNum = killNum.value();
        definition.regStandard = standard.value();
        definition.regMin = minimum.value();
        definition.regMax = maximum.value();

        for (std::size_t i = 0; i < definition.regDelta.size(); ++i) {
            const auto column = "RegDelta" + std::to_string(i);
            auto text = Cell(table, row, column);
            if (!text.ok()) {
                return Result<std::vector<MobRegenDefinition>>::Failure(
                    "MobRegen line " + std::to_string(row.line) + " is missing " + column);
            }
            auto value = ParseI32(text.value(), column, row.line);
            if (!value.ok()) return Result<std::vector<MobRegenDefinition>>::Failure(value.error());
            definition.regDelta[i] = value.value();
        }

        for (std::size_t i = 0; i < definition.regSec.size(); ++i) {
            const auto column = "RegSec" + std::to_string(i);
            auto text = Cell(table, row, column);
            if (!text.ok()) {
                return Result<std::vector<MobRegenDefinition>>::Failure(
                    "MobRegen line " + std::to_string(row.line) + " is missing " + column);
            }
            auto value = ParseI32(text.value(), column, row.line);
            if (!value.ok()) return Result<std::vector<MobRegenDefinition>>::Failure(value.error());
            definition.regSec[i] = value.value();
        }

        mobs.push_back(std::move(definition));
    }

    return Result<std::vector<MobRegenDefinition>>::Success(std::move(mobs));
}

}

Result<MapSpawnDefinition> BuildMapSpawnDefinition(
    std::string mapName,
    std::string sourcePath,
    const WorldTextDocument& document) {
    const auto* groupTable = document.findTable("MobRegenGroup");
    const auto* mobTable = document.findTable("MobRegen");
    if (!groupTable || !mobTable) {
        return Result<MapSpawnDefinition>::Failure(
            "MobRegen document must contain MobRegenGroup and MobRegen tables");
    }

    auto groups = BuildGroups(*groupTable);
    if (!groups.ok()) return Result<MapSpawnDefinition>::Failure(groups.error());
    auto mobs = BuildMobs(*mobTable);
    if (!mobs.ok()) return Result<MapSpawnDefinition>::Failure(mobs.error());

    MapSpawnDefinition result;
    result.mapName = std::move(mapName);
    result.sourcePath = std::move(sourcePath);
    result.groups = std::move(groups).value();
    result.mobs = std::move(mobs).value();
    return Result<MapSpawnDefinition>::Success(std::move(result));
}

Result<std::vector<MapSpawnDefinition>> LoadMobRegenDirectory(const std::filesystem::path& root) {
    std::error_code ec;
    if (!std::filesystem::is_directory(root, ec) || ec) {
        return Result<std::vector<MapSpawnDefinition>>::Failure(
            "MobRegen data directory not found: " + root.string());
    }

    std::vector<std::filesystem::path> files;
    for (std::filesystem::recursive_directory_iterator it(root, ec), end; it != end; it.increment(ec)) {
        if (ec) {
            return Result<std::vector<MapSpawnDefinition>>::Failure(
                "cannot enumerate MobRegen data directory: " + root.string());
        }
        if (!it->is_regular_file()) continue;
        const auto extension = it->path().extension().string();
        if (extension != ".txt" && extension != ".TXT") continue;
        files.push_back(it->path());
    }
    if (ec) {
        return Result<std::vector<MapSpawnDefinition>>::Failure(
            "cannot enumerate MobRegen data directory: " + root.string());
    }

    std::sort(files.begin(), files.end());
    std::vector<MapSpawnDefinition> result;
    result.reserve(files.size());

    for (const auto& file : files) {
        auto document = LoadWorldText(file);
        if (!document.ok()) return Result<std::vector<MapSpawnDefinition>>::Failure(document.error());

        auto relative = std::filesystem::relative(file, root, ec);
        if (ec) {
            ec.clear();
            relative = file.filename();
        }

        auto map = BuildMapSpawnDefinition(
            file.stem().string(),
            relative.generic_string(),
            document.value());
        if (!map.ok()) {
            return Result<std::vector<MapSpawnDefinition>>::Failure(
                file.string() + ": " + map.error());
        }
        result.push_back(std::move(map).value());
    }

    return Result<std::vector<MapSpawnDefinition>>::Success(std::move(result));
}

Result<std::vector<NpcSpawnDefinition>> BuildNpcSpawns(const WorldTextDocument& document) {
    const auto* table = document.findTable("ShineNPC");
    if (!table) {
        return Result<std::vector<NpcSpawnDefinition>>::Failure("NPC.txt does not contain ShineNPC");
    }

    std::vector<NpcSpawnDefinition> result;
    result.reserve(table->rows.size());
    for (const auto& row : table->rows) {
        auto mobName = Cell(*table, row, "MobName");
        auto mapName = Cell(*table, row, "Map");
        auto xText = Cell(*table, row, "Coord-X");
        auto yText = Cell(*table, row, "Coord-Y");
        auto directionText = Cell(*table, row, "Direct");
        auto menuText = Cell(*table, row, "NPCMenu");
        auto role = Cell(*table, row, "Role");
        auto roleArg0 = Cell(*table, row, "RoleArg0");
        if (!mobName.ok() || !mapName.ok() || !xText.ok() || !yText.ok() || !directionText.ok() ||
            !menuText.ok() || !role.ok() || !roleArg0.ok()) {
            return Result<std::vector<NpcSpawnDefinition>>::Failure(
                "NPC.txt line " + std::to_string(row.line) + " is missing a ShineNPC column");
        }

        auto x = ParseU32(xText.value(), "Coord-X", row.line);
        auto y = ParseU32(yText.value(), "Coord-Y", row.line);
        auto direction = ParseI16(directionText.value(), "Direct", row.line);
        auto menu = ParseU8(menuText.value(), "NPCMenu", row.line);
        if (!x.ok() || !y.ok() || !direction.ok() || !menu.ok()) {
            return Result<std::vector<NpcSpawnDefinition>>::Failure(
                "NPC.txt line " + std::to_string(row.line) + " has an invalid ShineNPC value");
        }

        result.push_back(NpcSpawnDefinition{
            std::string(mobName.value()),
            std::string(mapName.value()),
            x.value(),
            y.value(),
            direction.value(),
            menu.value() != 0,
            std::string(role.value()),
            std::string(roleArg0.value()),
        });
    }

    return Result<std::vector<NpcSpawnDefinition>>::Success(std::move(result));
}

Result<std::vector<NpcLinkDefinition>> BuildNpcLinks(const WorldTextDocument& document) {
    const auto* table = document.findTable("LinkTable");
    if (!table) {
        return Result<std::vector<NpcLinkDefinition>>::Failure("NPC.txt does not contain LinkTable");
    }

    std::vector<NpcLinkDefinition> result;
    result.reserve(table->rows.size());
    for (const auto& row : table->rows) {
        auto argument = Cell(*table, row, "argument");
        auto mapServer = Cell(*table, row, "MapServer");
        auto mapClient = Cell(*table, row, "MapClient");
        auto xText = Cell(*table, row, "Coord-X");
        auto yText = Cell(*table, row, "Coord-Y");
        auto directionText = Cell(*table, row, "Direct");
        auto levelFromText = Cell(*table, row, "LevelFrom");
        auto levelToText = Cell(*table, row, "LevelTo");
        auto partyText = Cell(*table, row, "Party");
        if (!argument.ok() || !mapServer.ok() || !mapClient.ok() || !xText.ok() || !yText.ok() ||
            !directionText.ok() || !levelFromText.ok() || !levelToText.ok() || !partyText.ok()) {
            return Result<std::vector<NpcLinkDefinition>>::Failure(
                "NPC.txt line " + std::to_string(row.line) + " is missing a LinkTable column");
        }

        auto x = ParseU32(xText.value(), "Coord-X", row.line);
        auto y = ParseU32(yText.value(), "Coord-Y", row.line);
        auto direction = ParseI16(directionText.value(), "Direct", row.line);
        auto levelFrom = ParseU16(levelFromText.value(), "LevelFrom", row.line);
        auto levelTo = ParseU16(levelToText.value(), "LevelTo", row.line);
        auto party = ParseU8(partyText.value(), "Party", row.line);
        if (!x.ok() || !y.ok() || !direction.ok() || !levelFrom.ok() || !levelTo.ok() || !party.ok()) {
            return Result<std::vector<NpcLinkDefinition>>::Failure(
                "NPC.txt line " + std::to_string(row.line) + " has an invalid LinkTable value");
        }

        result.push_back(NpcLinkDefinition{
            std::string(argument.value()),
            std::string(mapServer.value()),
            std::string(mapClient.value()),
            x.value(),
            y.value(),
            direction.value(),
            levelFrom.value(),
            levelTo.value(),
            party.value() != 0,
        });
    }

    return Result<std::vector<NpcLinkDefinition>>::Success(std::move(result));
}

}
