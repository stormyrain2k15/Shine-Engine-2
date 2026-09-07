#include "TW2012/Data/WorldText.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace Shine::TW2012::Data {
namespace {

std::string_view TrimView(std::string_view value) {
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front()))) value.remove_prefix(1);
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) value.remove_suffix(1);
    return value;
}

std::string Trim(std::string_view value) {
    const auto trimmed = TrimView(value);
    return std::string(trimmed.begin(), trimmed.end());
}

std::string LowerAscii(std::string_view value) {
    std::string result;
    result.reserve(value.size());
    for (const unsigned char c : value) result.push_back(static_cast<char>(std::tolower(c)));
    return result;
}

std::vector<std::string> SplitTabs(std::string_view line) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    for (;;) {
        const auto tab = line.find('\t', start);
        const auto end = tab == std::string_view::npos ? line.size() : tab;
        fields.push_back(Trim(line.substr(start, end - start)));
        if (tab == std::string_view::npos) break;
        start = tab + 1;
    }
    return fields;
}

void TrimOuterEmpty(std::vector<std::string>& fields) {
    while (!fields.empty() && fields.front().empty()) fields.erase(fields.begin());
    while (!fields.empty() && fields.back().empty()) fields.pop_back();
}

void ApplyColumnTypes(WorldTable& table, std::vector<std::string> values) {
    TrimOuterEmpty(values);
    if (table.columns.size() < values.size()) table.columns.resize(values.size());
    for (std::size_t i = 0; i < values.size(); ++i) table.columns[i].type = std::move(values[i]);
}

void ApplyColumnNames(WorldTable& table, std::vector<std::string> values) {
    TrimOuterEmpty(values);
    if (table.columns.size() < values.size()) table.columns.resize(values.size());
    for (std::size_t i = 0; i < values.size(); ++i) table.columns[i].name = std::move(values[i]);
}

Result<std::vector<std::string>> NormalizeRecord(
    std::vector<std::string> values,
    std::size_t expected,
    std::size_t line,
    std::string_view tableName) {
    if (expected == 0) {
        TrimOuterEmpty(values);
        return Result<std::vector<std::string>>::Success(std::move(values));
    }

    while (values.size() > expected && !values.empty() && values.back().empty()) values.pop_back();
    while (values.size() > expected && !values.empty() && values.front().empty()) values.erase(values.begin());
    if (values.size() > expected) {
        return Result<std::vector<std::string>>::Failure(
            "World text line " + std::to_string(line) + " table " + std::string(tableName) +
            " has " + std::to_string(values.size()) + " fields; expected " + std::to_string(expected));
    }
    values.resize(expected);
    return Result<std::vector<std::string>>::Success(std::move(values));
}

}

std::optional<std::size_t> WorldTable::columnIndex(std::string_view column) const noexcept {
    for (std::size_t i = 0; i < columns.size(); ++i) {
        if (columns[i].name == column) return i;
    }
    return std::nullopt;
}

const WorldTable* WorldTextDocument::findTable(std::string_view name) const noexcept {
    for (const auto& table : tables_) if (table.name == name) return &table;
    return nullptr;
}

WorldTable* WorldTextDocument::findTable(std::string_view name) noexcept {
    for (auto& table : tables_) if (table.name == name) return &table;
    return nullptr;
}

Result<WorldTextDocument> ParseWorldText(std::string_view text) {
    WorldTextDocument document;
    WorldTable* current = nullptr;

    std::size_t lineNumber = 0;
    std::size_t start = 0;
    while (start <= text.size()) {
        const auto newline = text.find('\n', start);
        const auto end = newline == std::string_view::npos ? text.size() : newline;
        auto line = TrimView(text.substr(start, end - start));
        ++lineNumber;

        if (!line.empty() && line.front() != ';') {
            auto fields = SplitTabs(line);
            std::size_t directiveIndex = 0;
            while (directiveIndex < fields.size() && fields[directiveIndex].empty()) ++directiveIndex;
            if (directiveIndex < fields.size() && !fields[directiveIndex].empty() && fields[directiveIndex].front() != ';') {
                const auto directive = LowerAscii(fields[directiveIndex]);
                std::vector<std::string> payload;
                payload.reserve(fields.size() - directiveIndex - 1);
                for (std::size_t i = directiveIndex + 1; i < fields.size(); ++i) payload.push_back(std::move(fields[i]));

                if (directive == "#table") {
                    TrimOuterEmpty(payload);
                    if (payload.empty() || payload.front().empty()) {
                        return Result<WorldTextDocument>::Failure("World text line " + std::to_string(lineNumber) + " has #Table without a name");
                    }
                    const std::string tableName = payload.front();
                    current = document.findTable(tableName);
                    if (!current) {
                        document.tables_.push_back(WorldTable{tableName, {}, {}});
                        current = &document.tables_.back();
                    }
                } else if (directive == "#columntype") {
                    if (!current) return Result<WorldTextDocument>::Failure("World text line " + std::to_string(lineNumber) + " has #ColumnType before #Table");
                    ApplyColumnTypes(*current, std::move(payload));
                } else if (directive == "#columnname") {
                    if (!current) return Result<WorldTextDocument>::Failure("World text line " + std::to_string(lineNumber) + " has #ColumnName before #Table");
                    ApplyColumnNames(*current, std::move(payload));
                } else if (directive == "#record") {
                    if (!current) return Result<WorldTextDocument>::Failure("World text line " + std::to_string(lineNumber) + " has #Record before #Table");
                    auto normalized = NormalizeRecord(std::move(payload), current->columns.size(), lineNumber, current->name);
                    if (!normalized.ok()) return Result<WorldTextDocument>::Failure(normalized.error());
                    current->rows.push_back(WorldRow{lineNumber, std::move(normalized).value()});
                } else if (directive == "#recordin") {
                    std::size_t targetIndex = 0;
                    while (targetIndex < payload.size() && payload[targetIndex].empty()) ++targetIndex;
                    if (targetIndex >= payload.size()) {
                        return Result<WorldTextDocument>::Failure("World text line " + std::to_string(lineNumber) + " has #RecordIn without a table name");
                    }
                    const std::string tableName = payload[targetIndex];
                    auto* target = document.findTable(tableName);
                    if (!target) {
                        document.tables_.push_back(WorldTable{tableName, {}, {}});
                        target = &document.tables_.back();
                    }
                    std::vector<std::string> values;
                    for (std::size_t i = targetIndex + 1; i < payload.size(); ++i) values.push_back(std::move(payload[i]));
                    auto normalized = NormalizeRecord(std::move(values), target->columns.size(), lineNumber, target->name);
                    if (!normalized.ok()) return Result<WorldTextDocument>::Failure(normalized.error());
                    target->rows.push_back(WorldRow{lineNumber, std::move(normalized).value()});
                }
            }
        }

        if (newline == std::string_view::npos) break;
        start = newline + 1;
    }

    return Result<WorldTextDocument>::Success(std::move(document));
}

Result<WorldTextDocument> LoadWorldText(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) return Result<WorldTextDocument>::Failure("cannot open World text file: " + path.string());
    const auto size = input.tellg();
    if (size < 0) return Result<WorldTextDocument>::Failure("cannot determine World text file size: " + path.string());
    input.seekg(0, std::ios::beg);
    std::string text(static_cast<std::size_t>(size), '\0');
    if (!text.empty()) {
        input.read(text.data(), static_cast<std::streamsize>(text.size()));
        if (!input) return Result<WorldTextDocument>::Failure("cannot read complete World text file: " + path.string());
    }
    auto result = ParseWorldText(text);
    if (!result.ok()) return Result<WorldTextDocument>::Failure(path.string() + ": " + result.error());
    return result;
}

}
