#include "TW2012/Zone/MapLoginParameterData.h"

#include <array>
#include <cstdint>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace Shine::TW2012::Zone {
namespace {

using ParameterBytes = std::array<Byte, Protocol::TW2012::kMapLoginAckParameterSize>;

struct ClassParameterRow {
    std::uint32_t strength{};
    std::uint32_t constitute{};
    std::uint32_t intelligence{};
    std::uint32_t dexterity{};
    std::uint32_t mentalPower{};
    std::uint32_t maxHpStone{};
    std::uint32_t maxSpStone{};
    std::uint32_t maxHp{};
    std::uint32_t maxSp{};
};

void WriteU32(ParameterBytes& out, std::size_t offset, std::uint32_t value) {
    out[offset + 0] = static_cast<Byte>(value & 0xFFU);
    out[offset + 1] = static_cast<Byte>((value >> 8U) & 0xFFU);
    out[offset + 2] = static_cast<Byte>((value >> 16U) & 0xFFU);
    out[offset + 3] = static_cast<Byte>((value >> 24U) & 0xFFU);
}

void WriteU64(ParameterBytes& out, std::size_t offset, std::uint64_t value) {
    WriteU32(out, offset, static_cast<std::uint32_t>(value & 0xFFFFFFFFULL));
    WriteU32(out, offset + 4, static_cast<std::uint32_t>(value >> 32U));
}

std::optional<std::string_view> ClassParameterFile(std::uint8_t classId) {
    static constexpr std::array<std::string_view, 26> names{
        "",
        "ParamFighterServer.txt",
        "ParamCleverFighterServer.txt",
        "ParamWarriorServer.txt",
        "ParamGladiatorServer.txt",
        "ParamKnightServer.txt",
        "ParamClericServer.txt",
        "ParamHighClericServer.txt",
        "ParamPaladinServer.txt",
        "ParamHolyKnightServer.txt",
        "ParamGuardianServer.txt",
        "ParamArcherServer.txt",
        "ParamHawkArcherServer.txt",
        "ParamScoutServer.txt",
        "ParamSharpShooterServer.txt",
        "ParamRangerServer.txt",
        "ParamMageServer.txt",
        "ParamWizMageServer.txt",
        "ParamEnchanterServer.txt",
        "ParamWarrockServer.txt",
        "ParamWizardServer.txt",
        "ParamJokerServer.txt",
        "ParamChaserServer.txt",
        "ParamCruelServer.txt",
        "ParamCloserServer.txt",
        "ParamAssassinServer.txt",
    };
    if (classId >= names.size() || names[classId].empty()) return std::nullopt;
    return names[classId];
}

std::vector<std::uint64_t> ParseRecordValues(std::string_view line) {
    std::istringstream stream{std::string(line)};
    std::string marker;
    stream >> marker;
    if (marker != "#record") return {};

    std::vector<std::uint64_t> values;
    std::uint64_t value = 0;
    while (stream >> value) values.push_back(value);
    return values;
}

Result<std::pair<std::uint64_t, std::uint64_t>> LoadExperienceBounds(
    const std::filesystem::path& path,
    std::uint8_t level) {
    std::ifstream input(path);
    if (!input) {
        return Result<std::pair<std::uint64_t, std::uint64_t>>::Failure(
            "cannot open TW2012 ChrCommon.txt: " + path.string());
    }

    const std::uint64_t previousLevel = level > 1 ? static_cast<std::uint64_t>(level - 1) : 0;
    std::optional<std::uint64_t> previous;
    std::optional<std::uint64_t> next;
    bool inStatTable = false;
    std::string line;
    while (std::getline(input, line)) {
        if (line.rfind("#table", 0) == 0) {
            std::istringstream table(line);
            std::string marker;
            std::string name;
            table >> marker >> name;
            inStatTable = name == "StatTable";
            continue;
        }
        if (!inStatTable || line.rfind("#record", 0) != 0) continue;
        const auto values = ParseRecordValues(line);
        if (values.size() < 2) continue;
        if (values[0] == previousLevel) previous = values[1];
        if (values[0] == level) next = values[1];
        if ((level <= 1 || previous.has_value()) && next.has_value()) break;
    }

    if (!next) {
        return Result<std::pair<std::uint64_t, std::uint64_t>>::Failure(
            "TW2012 ChrCommon StatTable is missing level " + std::to_string(level));
    }
    return Result<std::pair<std::uint64_t, std::uint64_t>>::Success(
        {level <= 1 ? 0ULL : previous.value_or(0ULL), *next});
}

Result<ClassParameterRow> LoadClassParameterRow(
    const std::filesystem::path& path,
    std::uint8_t level) {
    std::ifstream input(path);
    if (!input) {
        return Result<ClassParameterRow>::Failure(
            "cannot open TW2012 class parameter file: " + path.string());
    }

    bool inParamTable = false;
    std::string line;
    while (std::getline(input, line)) {
        if (line.rfind("#table", 0) == 0) {
            std::istringstream table(line);
            std::string marker;
            std::string name;
            table >> marker >> name;
            inParamTable = name == "Param";
            continue;
        }
        if (!inParamTable || line.rfind("#record", 0) != 0) continue;
        const auto values = ParseRecordValues(line);
        if (values.size() < 33 || values[0] != level) continue;

        ClassParameterRow row;
        row.strength = static_cast<std::uint32_t>(values[1]);
        row.constitute = static_cast<std::uint32_t>(values[2]);
        row.intelligence = static_cast<std::uint32_t>(values[3]);
        row.dexterity = static_cast<std::uint32_t>(values[5]);
        row.mentalPower = static_cast<std::uint32_t>(values[6]);
        row.maxHpStone = static_cast<std::uint32_t>(values[8]);
        row.maxSpStone = static_cast<std::uint32_t>(values[11]);
        row.maxHp = static_cast<std::uint32_t>(values[29]);
        row.maxSp = static_cast<std::uint32_t>(values[30]);
        return Result<ClassParameterRow>::Success(row);
    }

    return Result<ClassParameterRow>::Failure(
        "TW2012 class parameter table is missing level " + std::to_string(level));
}

void WriteStatPair(
    ParameterBytes& out,
    std::size_t offset,
    std::uint32_t base,
    std::uint32_t freeStat) {
    WriteU32(out, offset, base);
    WriteU32(out, offset + 4, base + freeStat);
}

}

Result<std::array<Byte, Protocol::TW2012::kMapLoginAckParameterSize>>
BuildMapLoginParameterData(
    const std::filesystem::path& worldDataRoot,
    const Protocol::TW2012::CharacterBaseData& base,
    const Protocol::TW2012::CharacterShapeData& shape) {
    if (base.level == 0) {
        return Result<ParameterBytes>::Failure("TW2012 MAP_LOGIN_ACK requires a nonzero level");
    }

    const auto classFile = ClassParameterFile(shape.classId);
    if (!classFile) {
        return Result<ParameterBytes>::Failure(
            "TW2012 MAP_LOGIN_ACK has no class parameter file for class " +
            std::to_string(shape.classId));
    }

    auto experience = LoadExperienceBounds(worldDataRoot / "ChrCommon.txt", base.level);
    if (!experience.ok()) return Result<ParameterBytes>::Failure(experience.error());

    auto classRow = LoadClassParameterRow(worldDataRoot / std::string(*classFile), base.level);
    if (!classRow.ok()) return Result<ParameterBytes>::Failure(classRow.error());

    ParameterBytes out{};
    const auto [previousExp, nextExp] = experience.value();
    const auto& row = classRow.value();

    WriteU64(out, 0x00, previousExp);
    WriteU64(out, 0x08, nextExp);

    WriteStatPair(out, 0x10, row.strength, base.strength);
    WriteStatPair(out, 0x18, row.constitute, base.constitute);
    WriteStatPair(out, 0x20, row.dexterity, base.dexterity);
    WriteStatPair(out, 0x28, row.intelligence, base.intelligence);
    // 0x30/0x34 are the retained Wisdom-era slots. The TW2012 Zone fill
    // routine skips them, so the zero-initialized values are intentional.
    WriteStatPair(out, 0x38, row.mentalPower, base.mentalPower);

    // Combat parameter pairs at 0x40..0x8F are derived by the original
    // per-class parameter engine from equipment/abstate state that is not yet
    // part of the proven Z4a WM fanout. Keep them zero for this boundary probe
    // rather than inventing formulas. The client-facing shape and offsets are
    // still exact and the next runtime packet is the acceptance criterion.

    // ChrCommon FreeStatCon/FreeStatMen tables are 1:1 for the persisted free
    // stat values used by this checkpoint, so these preserve the proven
    // class-row ceiling plus the returned free-stat contribution.
    WriteU32(out, 0x90, row.maxHp + base.constitute);
    WriteU32(out, 0x94, row.maxSp + base.mentalPower);
    WriteU32(out, 0x98, 0);
    WriteU32(out, 0x9C, row.maxHpStone);
    WriteU32(out, 0xA0, row.maxSpStone);

    // The original TW2012 login fill explicitly clears 0xA4..0xE3.
    return Result<ParameterBytes>::Success(out);
}

}
