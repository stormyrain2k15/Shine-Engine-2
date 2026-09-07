#pragma once

#include "Common/Result.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Shine::TW2012::Data {

struct WorldColumn {
    std::string type;
    std::string name;
};

struct WorldRow {
    std::size_t line{};
    std::vector<std::string> values;
};

struct WorldTable {
    std::string name;
    std::vector<WorldColumn> columns;
    std::vector<WorldRow> rows;

    [[nodiscard]] std::optional<std::size_t> columnIndex(std::string_view column) const noexcept;
};

class WorldTextDocument {
public:
    [[nodiscard]] const std::vector<WorldTable>& tables() const noexcept { return tables_; }
    [[nodiscard]] const WorldTable* findTable(std::string_view name) const noexcept;
    [[nodiscard]] WorldTable* findTable(std::string_view name) noexcept;

private:
    friend Result<WorldTextDocument> ParseWorldText(std::string_view text);
    std::vector<WorldTable> tables_;
};

[[nodiscard]] Result<WorldTextDocument> ParseWorldText(std::string_view text);
[[nodiscard]] Result<WorldTextDocument> LoadWorldText(const std::filesystem::path& path);

}
