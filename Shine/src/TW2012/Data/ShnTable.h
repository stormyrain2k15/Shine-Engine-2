#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace Shine::TW2012::Data {

using ShnRawBytes = std::vector<std::uint8_t>;
using ShnValue = std::variant<
    std::uint8_t,
    std::uint16_t,
    std::uint32_t,
    std::int8_t,
    std::int16_t,
    std::int32_t,
    float,
    std::string,
    ShnRawBytes>;

struct ShnColumn {
    std::string name;
    std::uint32_t type{};
    std::int32_t length{};
};

struct ShnRow {
    std::uint16_t prefix{};
    std::vector<ShnValue> values;
};

class ShnTable {
public:
    [[nodiscard]] std::uint32_t header() const noexcept { return header_; }
    [[nodiscard]] std::uint32_t recordLength() const noexcept { return recordLength_; }
    [[nodiscard]] const std::vector<ShnColumn>& columns() const noexcept { return columns_; }
    [[nodiscard]] const std::vector<ShnRow>& rows() const noexcept { return rows_; }

    [[nodiscard]] std::optional<std::size_t> columnIndex(std::string_view name) const noexcept;
    [[nodiscard]] Result<std::uint64_t> unsignedAt(std::size_t row, std::string_view column) const;
    [[nodiscard]] Result<std::int64_t> signedAt(std::size_t row, std::string_view column) const;
    [[nodiscard]] Result<float> floatAt(std::size_t row, std::string_view column) const;
    [[nodiscard]] Result<std::string_view> stringAt(std::size_t row, std::string_view column) const;

private:
    friend Result<ShnTable> ParseShnTable(ByteView encryptedFile);

    std::uint32_t header_{};
    std::uint32_t recordLength_{};
    std::vector<ShnColumn> columns_;
    std::vector<ShnRow> rows_;
};

[[nodiscard]] Result<ShnTable> ParseShnTable(ByteView encryptedFile);
[[nodiscard]] Result<ShnTable> LoadShnTable(const std::filesystem::path& path);

}
