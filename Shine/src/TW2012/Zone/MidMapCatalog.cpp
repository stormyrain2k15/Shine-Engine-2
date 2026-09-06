#include "TW2012/Zone/MidMapCatalog.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace Shine::TW2012::Zone {
namespace {

std::string_view Trim(std::string_view value) {
    while (!value.empty() &&
           (value.front() == ' ' || value.front() == '\t' || value.front() == '\r' || value.front() == '\n')) {
        value.remove_prefix(1);
    }
    while (!value.empty() &&
           (value.back() == ' ' || value.back() == '\t' || value.back() == '\r' || value.back() == '\n')) {
        value.remove_suffix(1);
    }
    return value;
}

std::vector<std::string_view> SplitTabs(std::string_view line) {
    std::vector<std::string_view> fields;
    std::size_t begin = 0;
    for (;;) {
        const auto end = line.find('\t', begin);
        if (end == std::string_view::npos) {
            fields.push_back(line.substr(begin));
            break;
        }
        fields.push_back(line.substr(begin, end - begin));
        begin = end + 1;
    }
    return fields;
}

std::optional<std::size_t> FindColumn(
    const std::vector<std::string_view>& columns,
    std::string_view name) {
    for (std::size_t i = 0; i < columns.size(); ++i) {
        if (Trim(columns[i]) == name) return i;
    }
    return std::nullopt;
}

Result<std::array<Byte, Protocol::TW2012::kMidSubRangeTextSize>> MakeSubRange(
    std::string_view text) {
    using SubRange = std::array<Byte, Protocol::TW2012::kMidSubRangeTextSize>;
    text = Trim(text);
    if (text.empty() || text == "-" || text.size() > SubRange{}.size()) {
        return Result<SubRange>::Failure("TW2012 MID sub-range must contain 1..4 bytes");
    }
    SubRange out{};
    for (std::size_t i = 0; i < text.size(); ++i) {
        out[i] = static_cast<Byte>(static_cast<unsigned char>(text[i]));
    }
    return Result<SubRange>::Success(out);
}

Result<std::uint16_t> ParseZoneNo(std::string_view text) {
    text = Trim(text);
    unsigned value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || value > 0xFFFFU) {
        return Result<std::uint16_t>::Failure("TW2012 MID Field nation column is not a u16 zone number");
    }
    return Result<std::uint16_t>::Success(static_cast<std::uint16_t>(value));
}

}

Result<std::vector<Protocol::TW2012::MidMapInfo>> LoadMidMapCatalog(
    const std::filesystem::path& fieldPath,
    std::string_view nationColumn) {
    using namespace Protocol::TW2012;

    std::ifstream input(fieldPath, std::ios::binary);
    if (!input) {
        return Result<std::vector<MidMapInfo>>::Failure(
            "cannot open TW2012 Hero/World/Field.txt: " + fieldPath.string());
    }

    std::vector<MidMapInfo> maps;
    std::set<std::string> seenNames;
    bool inFieldList = false;
    bool foundFieldList = false;
    bool foundColumns = false;
    std::optional<std::size_t> mapColumn;
    std::optional<std::size_t> subFromColumn;
    std::optional<std::size_t> subToColumn;
    std::optional<std::size_t> nationZoneColumn;

    std::string line;
    while (std::getline(input, line)) {
        const std::string_view lineView(line);
        const auto fields = SplitTabs(lineView);
        if (fields.empty()) continue;
        const auto directive = Trim(fields[0]);

        if (directive == "#Table") {
            if (inFieldList) break;
            inFieldList = fields.size() >= 2 && Trim(fields[1]) == "FieldList";
            if (inFieldList) foundFieldList = true;
            continue;
        }
        if (!inFieldList) continue;

        if (directive == "#ColumnName") {
            if (fields.size() < 2) {
                return Result<std::vector<MidMapInfo>>::Failure(
                    "TW2012 FieldList #ColumnName has no columns");
            }
            std::vector<std::string_view> columns(fields.begin() + 1, fields.end());
            mapColumn = FindColumn(columns, "MapIDClient");
            subFromColumn = FindColumn(columns, "SubFrom");
            subToColumn = FindColumn(columns, "SubTo");
            nationZoneColumn = FindColumn(columns, nationColumn);
            if (!mapColumn || !subFromColumn || !subToColumn || !nationZoneColumn) {
                return Result<std::vector<MidMapInfo>>::Failure(
                    "TW2012 FieldList is missing MapIDClient/SubFrom/SubTo or nation column " +
                    std::string(nationColumn));
            }
            foundColumns = true;
            continue;
        }

        if (directive != "#Record" || !foundColumns) continue;
        const auto maxIndex = std::max({*mapColumn, *subFromColumn, *subToColumn, *nationZoneColumn});
        if (fields.size() <= maxIndex + 1) {
            return Result<std::vector<MidMapInfo>>::Failure(
                "TW2012 FieldList record is shorter than its declared columns");
        }

        const auto mapNameText = Trim(fields[*mapColumn + 1]);
        if (!mapNameText.starts_with("MI_")) continue;

        auto mapName = MakeMidName3(mapNameText);
        if (!mapName.ok()) {
            return Result<std::vector<MidMapInfo>>::Failure(
                "TW2012 MID Field map name invalid: " + std::string(mapNameText));
        }
        auto subFrom = MakeSubRange(fields[*subFromColumn + 1]);
        if (!subFrom.ok()) {
            return Result<std::vector<MidMapInfo>>::Failure(
                "TW2012 MID Field SubFrom invalid for " + std::string(mapNameText));
        }
        auto subTo = MakeSubRange(fields[*subToColumn + 1]);
        if (!subTo.ok()) {
            return Result<std::vector<MidMapInfo>>::Failure(
                "TW2012 MID Field SubTo invalid for " + std::string(mapNameText));
        }
        auto zoneNo = ParseZoneNo(fields[*nationZoneColumn + 1]);
        if (!zoneNo.ok()) {
            return Result<std::vector<MidMapInfo>>::Failure(
                "TW2012 MID Field nation assignment invalid for " + std::string(mapNameText));
        }

        if (!seenNames.insert(std::string(mapNameText)).second) {
            return Result<std::vector<MidMapInfo>>::Failure(
                "TW2012 MID Field contains duplicate map " + std::string(mapNameText));
        }

        maps.push_back(MidMapInfo{
            .mapName = mapName.value(),
            .subFrom = subFrom.value(),
            .subTo = subTo.value(),
            .zoneNo = zoneNo.value(),
        });
    }

    if (!foundFieldList) {
        return Result<std::vector<MidMapInfo>>::Failure("TW2012 Field.txt has no FieldList table");
    }
    if (!foundColumns) {
        return Result<std::vector<MidMapInfo>>::Failure("TW2012 FieldList has no #ColumnName row");
    }
    return Result<std::vector<MidMapInfo>>::Success(std::move(maps));
}

}
