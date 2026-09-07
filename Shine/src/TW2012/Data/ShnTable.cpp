#include "TW2012/Data/ShnTable.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <limits>
#include <sstream>
#include <type_traits>

namespace Shine::TW2012::Data {
namespace {

std::uint16_t ReadU16(ByteView input, std::size_t offset) {
    return static_cast<std::uint16_t>(input[offset]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(input[offset + 1]) << 8U);
}

std::uint32_t ReadU32(ByteView input, std::size_t offset) {
    return static_cast<std::uint32_t>(input[offset]) |
        (static_cast<std::uint32_t>(input[offset + 1]) << 8U) |
        (static_cast<std::uint32_t>(input[offset + 2]) << 16U) |
        (static_cast<std::uint32_t>(input[offset + 3]) << 24U);
}

void DecryptShnBody(MutableByteView body) {
    if (body.empty()) return;
    Byte key = static_cast<Byte>(body.size());
    for (std::size_t remaining = body.size(); remaining > 0; --remaining) {
        const std::size_t i = remaining - 1;
        body[i] = static_cast<Byte>(body[i] ^ key);
        Byte next = static_cast<Byte>(i & 0x0FU);
        next = static_cast<Byte>(next + 0x55U);
        next = static_cast<Byte>(next ^ static_cast<Byte>(i * 11U));
        next = static_cast<Byte>(next ^ key);
        next = static_cast<Byte>(next ^ 0xAAU);
        key = next;
    }
}

class Reader {
public:
    explicit Reader(ByteView input) : input_(input) {}

    [[nodiscard]] bool CanRead(std::size_t count) const noexcept {
        return count <= input_.size() - std::min(position_, input_.size());
    }

    Result<std::uint8_t> U8() {
        if (!CanRead(1)) return Result<std::uint8_t>::Failure("unexpected end of SHN body while reading u8");
        return Result<std::uint8_t>::Success(input_[position_++]);
    }

    Result<std::int8_t> I8() {
        auto value = U8();
        if (!value.ok()) return Result<std::int8_t>::Failure(value.error());
        return Result<std::int8_t>::Success(static_cast<std::int8_t>(value.value()));
    }

    Result<std::uint16_t> U16() {
        if (!CanRead(2)) return Result<std::uint16_t>::Failure("unexpected end of SHN body while reading u16");
        const auto value = ReadU16(input_, position_);
        position_ += 2;
        return Result<std::uint16_t>::Success(value);
    }

    Result<std::int16_t> I16() {
        auto value = U16();
        if (!value.ok()) return Result<std::int16_t>::Failure(value.error());
        return Result<std::int16_t>::Success(static_cast<std::int16_t>(value.value()));
    }

    Result<std::uint32_t> U32() {
        if (!CanRead(4)) return Result<std::uint32_t>::Failure("unexpected end of SHN body while reading u32");
        const auto value = ReadU32(input_, position_);
        position_ += 4;
        return Result<std::uint32_t>::Success(value);
    }

    Result<std::int32_t> I32() {
        auto value = U32();
        if (!value.ok()) return Result<std::int32_t>::Failure(value.error());
        return Result<std::int32_t>::Success(static_cast<std::int32_t>(value.value()));
    }

    Result<float> Float() {
        auto bits = U32();
        if (!bits.ok()) return Result<float>::Failure(bits.error());
        float value{};
        const auto raw = bits.value();
        std::memcpy(&value, &raw, sizeof(value));
        return Result<float>::Success(value);
    }

    Result<std::string> FixedString(std::size_t length) {
        if (!CanRead(length)) return Result<std::string>::Failure("unexpected end of SHN body while reading fixed string");
        const auto* begin = reinterpret_cast<const char*>(input_.data() + position_);
        std::size_t used = 0;
        while (used < length && input_[position_ + used] != 0) ++used;
        std::string result(begin, begin + static_cast<std::ptrdiff_t>(used));
        position_ += length;
        return Result<std::string>::Success(std::move(result));
    }

    Result<std::string> NullString() {
        const auto begin = position_;
        while (position_ < input_.size() && input_[position_] != 0) ++position_;
        if (position_ == input_.size()) {
            return Result<std::string>::Failure("unterminated SHN null string");
        }
        std::string result(
            reinterpret_cast<const char*>(input_.data() + begin),
            reinterpret_cast<const char*>(input_.data() + position_));
        ++position_;
        return Result<std::string>::Success(std::move(result));
    }

    Result<ShnRawBytes> Raw(std::size_t length) {
        if (!CanRead(length)) return Result<ShnRawBytes>::Failure("unexpected end of SHN body while reading raw column");
        ShnRawBytes result(input_.begin() + static_cast<std::ptrdiff_t>(position_),
                           input_.begin() + static_cast<std::ptrdiff_t>(position_ + length));
        position_ += length;
        return Result<ShnRawBytes>::Success(std::move(result));
    }

private:
    ByteView input_;
    std::size_t position_{};
};

template <typename T>
Result<ShnValue> Lift(Result<T> value) {
    if (!value.ok()) return Result<ShnValue>::Failure(value.error());
    return Result<ShnValue>::Success(ShnValue(std::move(value).value()));
}

Result<ShnValue> ReadColumnValue(Reader& reader, const ShnColumn& column) {
    if (column.length < 0) {
        return Result<ShnValue>::Failure("SHN column has negative length: " + column.name);
    }

    switch (column.type) {
    case 0x01: return Lift(reader.U8());
    case 0x02: return Lift(reader.U16());
    case 0x03: return Lift(reader.U32());
    case 0x05: return Lift(reader.Float());
    case 0x09: return Lift(reader.FixedString(static_cast<std::size_t>(column.length)));
    case 0x0B: return Lift(reader.U32());
    case 0x0C: return Lift(reader.U8());
    case 0x0D: return Lift(reader.I16());
    case 0x10: return Lift(reader.U8());
    case 0x12: return Lift(reader.U32());
    case 0x14: return Lift(reader.I8());
    case 0x15: return Lift(reader.I16());
    case 0x16: return Lift(reader.I32());
    case 0x18: return Lift(reader.FixedString(static_cast<std::size_t>(column.length)));
    case 0x1A: return Lift(reader.NullString());
    case 0x1B: return Lift(reader.U32());
    default:   return Lift(reader.Raw(static_cast<std::size_t>(column.length)));
    }
}

std::string CellError(std::size_t row, std::size_t column, const ShnColumn& descriptor, std::string_view error) {
    std::ostringstream out;
    out << "SHN row " << row << " column " << column << " (" << descriptor.name
        << ", type=0x" << std::hex << descriptor.type << std::dec << "): " << error;
    return out.str();
}

}

std::optional<std::size_t> ShnTable::columnIndex(std::string_view name) const noexcept {
    for (std::size_t i = 0; i < columns_.size(); ++i) {
        if (columns_[i].name == name) return i;
    }
    return std::nullopt;
}

Result<std::uint64_t> ShnTable::unsignedAt(std::size_t row, std::string_view column) const {
    const auto index = columnIndex(column);
    if (!index) return Result<std::uint64_t>::Failure("SHN column not found: " + std::string(column));
    if (row >= rows_.size()) return Result<std::uint64_t>::Failure("SHN row index is outside table");
    if (*index >= rows_[row].values.size()) return Result<std::uint64_t>::Failure("SHN row does not contain requested column");
    const auto& value = rows_[row].values[*index];
    if (const auto* v = std::get_if<std::uint8_t>(&value)) return Result<std::uint64_t>::Success(*v);
    if (const auto* v = std::get_if<std::uint16_t>(&value)) return Result<std::uint64_t>::Success(*v);
    if (const auto* v = std::get_if<std::uint32_t>(&value)) return Result<std::uint64_t>::Success(*v);
    return Result<std::uint64_t>::Failure("SHN column is not unsigned numeric: " + std::string(column));
}

Result<std::int64_t> ShnTable::signedAt(std::size_t row, std::string_view column) const {
    const auto index = columnIndex(column);
    if (!index) return Result<std::int64_t>::Failure("SHN column not found: " + std::string(column));
    if (row >= rows_.size()) return Result<std::int64_t>::Failure("SHN row index is outside table");
    const auto& value = rows_[row].values[*index];
    if (const auto* v = std::get_if<std::int8_t>(&value)) return Result<std::int64_t>::Success(*v);
    if (const auto* v = std::get_if<std::int16_t>(&value)) return Result<std::int64_t>::Success(*v);
    if (const auto* v = std::get_if<std::int32_t>(&value)) return Result<std::int64_t>::Success(*v);
    return Result<std::int64_t>::Failure("SHN column is not signed numeric: " + std::string(column));
}

Result<float> ShnTable::floatAt(std::size_t row, std::string_view column) const {
    const auto index = columnIndex(column);
    if (!index) return Result<float>::Failure("SHN column not found: " + std::string(column));
    if (row >= rows_.size()) return Result<float>::Failure("SHN row index is outside table");
    const auto& value = rows_[row].values[*index];
    if (const auto* v = std::get_if<float>(&value)) return Result<float>::Success(*v);
    return Result<float>::Failure("SHN column is not float: " + std::string(column));
}

Result<std::string_view> ShnTable::stringAt(std::size_t row, std::string_view column) const {
    const auto index = columnIndex(column);
    if (!index) return Result<std::string_view>::Failure("SHN column not found: " + std::string(column));
    if (row >= rows_.size()) return Result<std::string_view>::Failure("SHN row index is outside table");
    const auto& value = rows_[row].values[*index];
    if (const auto* v = std::get_if<std::string>(&value)) return Result<std::string_view>::Success(*v);
    return Result<std::string_view>::Failure("SHN column is not string: " + std::string(column));
}

Result<ShnTable> ParseShnTable(ByteView encryptedFile) {
    if (encryptedFile.size() < 0x24U) {
        return Result<ShnTable>::Failure("SHN file is smaller than the 0x24-byte header");
    }

    const auto total = static_cast<std::size_t>(ReadU32(encryptedFile, 0x20U));
    if (total < 0x24U || total > encryptedFile.size()) {
        return Result<ShnTable>::Failure("SHN total length at 0x20 is outside the file");
    }

    ByteVector decoded(encryptedFile.begin(), encryptedFile.begin() + static_cast<std::ptrdiff_t>(total));
    DecryptShnBody(MutableByteView(decoded.data() + 0x24U, total - 0x24U));
    ByteView body(decoded.data() + 0x24U, total - 0x24U);
    if (body.size() < 16U) {
        return Result<ShnTable>::Failure("SHN decrypted body is smaller than the 16-byte table header");
    }

    Reader reader(body);
    auto header = reader.U32();
    auto recordCount = reader.U32();
    auto recordLength = reader.U32();
    auto columnCount = reader.U32();
    if (!header.ok() || !recordCount.ok() || !recordLength.ok() || !columnCount.ok()) {
        return Result<ShnTable>::Failure("cannot read SHN table header");
    }
    if (columnCount.value() > 10000U) {
        return Result<ShnTable>::Failure("SHN column count is implausibly large");
    }
    if (recordCount.value() > 10000000U) {
        return Result<ShnTable>::Failure("SHN record count is implausibly large");
    }

    ShnTable table;
    table.header_ = header.value();
    table.recordLength_ = recordLength.value();
    table.columns_.reserve(columnCount.value());

    for (std::uint32_t i = 0; i < columnCount.value(); ++i) {
        auto name = reader.FixedString(0x30U);
        auto type = reader.U32();
        auto length = reader.I32();
        if (!name.ok() || !type.ok() || !length.ok()) {
            return Result<ShnTable>::Failure("cannot read SHN column descriptor " + std::to_string(i));
        }
        if (length.value() < 0) {
            return Result<ShnTable>::Failure("SHN column has negative length: " + name.value());
        }
        table.columns_.push_back(ShnColumn{std::move(name).value(), type.value(), length.value()});
    }

    table.rows_.reserve(recordCount.value());
    for (std::uint32_t rowIndex = 0; rowIndex < recordCount.value(); ++rowIndex) {
        auto prefix = reader.U16();
        if (!prefix.ok()) {
            return Result<ShnTable>::Failure("cannot read SHN row prefix at row " + std::to_string(rowIndex));
        }
        ShnRow row;
        row.prefix = prefix.value();
        row.values.reserve(table.columns_.size());
        for (std::size_t columnIndex = 0; columnIndex < table.columns_.size(); ++columnIndex) {
            auto value = ReadColumnValue(reader, table.columns_[columnIndex]);
            if (!value.ok()) {
                return Result<ShnTable>::Failure(CellError(rowIndex, columnIndex, table.columns_[columnIndex], value.error()));
            }
            row.values.push_back(std::move(value).value());
        }
        table.rows_.push_back(std::move(row));
    }

    return Result<ShnTable>::Success(std::move(table));
}

Result<ShnTable> LoadShnTable(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) return Result<ShnTable>::Failure("cannot open SHN file: " + path.string());
    const auto size = input.tellg();
    if (size < 0) return Result<ShnTable>::Failure("cannot determine SHN file size: " + path.string());
    input.seekg(0, std::ios::beg);
    ByteVector bytes(static_cast<std::size_t>(size));
    if (!bytes.empty()) {
        input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!input) return Result<ShnTable>::Failure("cannot read complete SHN file: " + path.string());
    }
    auto result = ParseShnTable(bytes);
    if (!result.ok()) return Result<ShnTable>::Failure(path.string() + ": " + result.error());
    return result;
}

}
