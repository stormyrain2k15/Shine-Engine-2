#pragma once

#include "Common/Result.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace Shine::TW2012::Data {

struct NpcScheduleRecord {
    std::string mobIndex;
    std::uint16_t year{};
    std::uint8_t month{};
    std::uint8_t day{};
    std::uint8_t hour{};
    std::uint8_t minute{};
    std::uint16_t cycleHour{};
    std::uint8_t lifeHour{};
    bool isMessage{};
};

class NpcScheduleCatalog {
public:
    [[nodiscard]] static Result<NpcScheduleCatalog> Load(const std::filesystem::path& path);
    [[nodiscard]] static NpcScheduleCatalog BuildForTesting(std::vector<NpcScheduleRecord> rows);

    [[nodiscard]] std::size_t rowCount() const noexcept { return rows_.size(); }
    [[nodiscard]] const std::vector<NpcScheduleRecord>& rows() const noexcept { return rows_; }

private:
    std::vector<NpcScheduleRecord> rows_;
};

}
