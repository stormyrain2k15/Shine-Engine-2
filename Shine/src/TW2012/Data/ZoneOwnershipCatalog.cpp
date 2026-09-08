#include "TW2012/Data/ZoneOwnershipCatalog.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <limits>
#include <optional>
#include <sstream>
#include <vector>

namespace Shine::TW2012::Data {
namespace {

std::string_view Trim(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t' ||
                              value.front() == '\r' || value.front() == '\n')) {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' ||
                              value.back() == '\r' || value.back() == '\n')) {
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
            return fields;
        }
        fields.push_back(line.substr(begin, end - begin));
        begin = end + 1U;
    }
}

std::size_t FirstNonEmpty(const std::vector<std::string_view>& fields) {
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (!Trim(fields[i]).empty()) return i;
    }
    return fields.size();
}

std::optional<std::size_t> FindColumn(
    const std::vector<std::string>& columns,
    std::string_view name) {
    for (std::size_t i = 0; i < columns.size(); ++i) {
        if (columns[i] == name) return i;
    }
    return std::nullopt;
}

Result<unsigned> ParseUnsigned(std::string_view text, std::string_view what) {
    text = Trim(text);
    unsigned value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()) {
        return Result<unsigned>::Failure(std::string(what) + " is not an unsigned integer");
    }
    return Result<unsigned>::Success(value);
}

bool HasRange(const ZoneOwnedMap& map) {
    return !map.subFrom.empty() && map.subFrom != "-" &&
           !map.subTo.empty() && map.subTo != "-";
}

Result<std::pair<unsigned, unsigned>> ParseRange(const ZoneOwnedMap& map) {
    auto from = ParseUnsigned(map.subFrom, "Field SubFrom");
    auto to = ParseUnsigned(map.subTo, "Field SubTo");
    if (!from.ok()) return Result<std::pair<unsigned, unsigned>>::Failure(from.error());
    if (!to.ok()) return Result<std::pair<unsigned, unsigned>>::Failure(to.error());
    if (from.value() > to.value()) {
        return Result<std::pair<unsigned, unsigned>>::Failure(
            "Field SubFrom exceeds SubTo for " + map.mapIdClient);
    }
    return Result<std::pair<unsigned, unsigned>>::Success({from.value(), to.value()});
}

std::string ExpandName(const ZoneOwnedMap& map, unsigned value) {
    const auto width = map.subFrom.size();
    auto digits = std::to_string(value);
    if (digits.size() < width) digits.insert(digits.begin(), width - digits.size(), '0');
    return map.mapIdClient + digits;
}

Result<ZoneOwnershipCatalog> ParseCatalog(
    std::string_view fieldText,
    std::string_view nationColumn,
    std::uint16_t zoneId) {
    std::vector<ZoneOwnedMap> ownedMaps;
    std::istringstream input{std::string(fieldText)};
    std::string line;
    bool inFieldList = false;
    bool foundFieldList = false;
    bool foundColumns = false;
    std::vector<std::string> columns;
    std::size_t sourceOrder = 0;

    while (std::getline(input, line)) {
        auto fields = SplitTabs(line);
        const auto directiveIndex = FirstNonEmpty(fields);
        if (directiveIndex == fields.size()) continue;
        const auto directive = Trim(fields[directiveIndex]);

        if (directive == "#Table" || directive == "#table") {
            const auto table = directiveIndex + 1U < fields.size()
                ? Trim(fields[directiveIndex + 1U]) : std::string_view{};
            inFieldList = table == "FieldList";
            foundFieldList = foundFieldList || inFieldList;
            continue;
        }
        if (!inFieldList) continue;

        if (directive == "#ColumnName" || directive == "#columnname") {
            columns.clear();
            for (std::size_t i = directiveIndex + 1U; i < fields.size(); ++i) {
                const auto value = Trim(fields[i]);
                if (!value.empty()) columns.emplace_back(value);
            }
            foundColumns = true;
            continue;
        }
        if (directive != "#Record" && directive != "#record") continue;
        if (!foundColumns) {
            return Result<ZoneOwnershipCatalog>::Failure(
                "FieldList record appeared before #ColumnName");
        }

        const auto mapColumn = FindColumn(columns, "MapIDClient");
        const auto subFromColumn = FindColumn(columns, "SubFrom");
        const auto subToColumn = FindColumn(columns, "SubTo");
        const auto serialColumn = FindColumn(columns, "Serial");
        const auto zoneColumn = FindColumn(columns, nationColumn);
        if (!mapColumn || !subFromColumn || !subToColumn || !serialColumn || !zoneColumn) {
            return Result<ZoneOwnershipCatalog>::Failure(
                "FieldList is missing MapIDClient/SubFrom/SubTo/Serial or nation column " +
                std::string(nationColumn));
        }

        std::vector<std::string_view> values;
        for (std::size_t i = directiveIndex + 1U; i < fields.size(); ++i) {
            values.push_back(Trim(fields[i]));
        }
        const auto needed = std::max({*mapColumn, *subFromColumn, *subToColumn, *serialColumn, *zoneColumn});
        if (values.size() <= needed) {
            return Result<ZoneOwnershipCatalog>::Failure("FieldList record is shorter than its columns");
        }

        auto rowZone = ParseUnsigned(values[*zoneColumn], "Field nation zone");
        if (!rowZone.ok() || rowZone.value() > std::numeric_limits<std::uint16_t>::max()) {
            return Result<ZoneOwnershipCatalog>::Failure(
                "invalid Field nation assignment at source row " + std::to_string(sourceOrder));
        }
        const auto rowOrder = sourceOrder++;
        if (rowZone.value() != zoneId) continue;

        auto serial = ParseUnsigned(values[*serialColumn], "Field Serial");
        if (!serial.ok() || serial.value() > std::numeric_limits<std::uint8_t>::max()) {
            return Result<ZoneOwnershipCatalog>::Failure(
                "invalid Field Serial for " + std::string(values[*mapColumn]));
        }

        ZoneOwnedMap map{
            std::string(values[*mapColumn]),
            std::string(values[*subFromColumn]),
            std::string(values[*subToColumn]),
            static_cast<std::uint8_t>(serial.value()),
            rowOrder,
        };
        if (map.mapIdClient.empty() || map.mapIdClient == "-") {
            return Result<ZoneOwnershipCatalog>::Failure("owned Field row has no MapIDClient");
        }
        if (HasRange(map)) {
            auto range = ParseRange(map);
            if (!range.ok()) return Result<ZoneOwnershipCatalog>::Failure(range.error());
        }
        ownedMaps.push_back(std::move(map));
    }

    if (!foundFieldList) {
        return Result<ZoneOwnershipCatalog>::Failure("Field.txt has no FieldList table");
    }
    if (!foundColumns) {
        return Result<ZoneOwnershipCatalog>::Failure("FieldList has no #ColumnName row");
    }
    return Result<ZoneOwnershipCatalog>::Success(
        ZoneOwnershipCatalog::FromMaps(std::move(ownedMaps)));
}

}

ZoneOwnershipCatalog ZoneOwnershipCatalog::FromMaps(std::vector<ZoneOwnedMap> maps) {
    ZoneOwnershipCatalog catalog;
    catalog.maps_ = std::move(maps);
    return catalog;
}

Result<ZoneOwnershipCatalog> ZoneOwnershipCatalog::Load(
    const std::filesystem::path& fieldPath,
    std::string_view nationColumn,
    std::uint16_t zoneId) {
    std::ifstream input(fieldPath, std::ios::binary);
    if (!input) {
        return Result<ZoneOwnershipCatalog>::Failure("cannot open Field.txt: " + fieldPath.string());
    }
    std::ostringstream text;
    text << input.rdbuf();
    return ParseCatalog(text.str(), nationColumn, zoneId);
}

Result<ZoneOwnershipCatalog> ZoneOwnershipCatalog::ParseForTesting(
    std::string_view fieldText,
    std::string_view nationColumn,
    std::uint16_t zoneId) {
    return ParseCatalog(fieldText, nationColumn, zoneId);
}

const ZoneOwnedMap* ZoneOwnershipCatalog::find(std::string_view mapName) const noexcept {
    for (const auto& map : maps_) {
        if (map.mapIdClient == mapName) return &map;
        if (!HasRange(map)) continue;
        auto range = ParseRange(map);
        if (!range.ok()) continue;
        for (unsigned value = range.value().first; value <= range.value().second; ++value) {
            if (ExpandName(map, value) == mapName) return &map;
            if (value == std::numeric_limits<unsigned>::max()) break;
        }
    }
    return nullptr;
}

bool ZoneOwnershipCatalog::owns(std::string_view mapName) const noexcept {
    return find(mapName) != nullptr;
}

std::vector<std::string> ZoneOwnershipCatalog::expandedMapNames() const {
    std::vector<std::string> names;
    for (const auto& map : maps_) {
        if (!HasRange(map)) {
            names.push_back(map.mapIdClient);
            continue;
        }
        auto range = ParseRange(map);
        if (!range.ok()) continue;
        for (unsigned value = range.value().first; value <= range.value().second; ++value) {
            names.push_back(ExpandName(map, value));
            if (value == std::numeric_limits<unsigned>::max()) break;
        }
    }
    return names;
}

}
