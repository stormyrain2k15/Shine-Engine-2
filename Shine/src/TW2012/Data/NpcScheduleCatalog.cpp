#include "TW2012/Data/NpcScheduleCatalog.h"

#include "TW2012/Data/ShnTable.h"

#include <limits>
#include <utility>

namespace Shine::TW2012::Data {

NpcScheduleCatalog NpcScheduleCatalog::BuildForTesting(std::vector<NpcScheduleRecord> rows) {
    NpcScheduleCatalog catalog;
    catalog.rows_ = std::move(rows);
    return catalog;
}

Result<NpcScheduleCatalog> NpcScheduleCatalog::Load(const std::filesystem::path& path) {
    auto table = LoadShnTable(path);
    if (!table.ok()) return Result<NpcScheduleCatalog>::Failure(table.error());

    constexpr const char* columns[] = {
        "Mob_Inx", "NS_Year", "NS_Month", "NS_Day", "NS_Hour",
        "NS_Minute", "NS_CycleHour", "NS_LifeHour", "NS_IsMsg",
    };
    for (const auto* column : columns) {
        if (!table.value().columnIndex(column)) {
            return Result<NpcScheduleCatalog>::Failure(
                "NpcSchedule.shn is missing native column: " + std::string(column));
        }
    }

    std::vector<NpcScheduleRecord> rows;
    rows.reserve(table.value().rows().size());
    for (std::size_t row = 0; row < table.value().rows().size(); ++row) {
        auto mobIndex = table.value().stringAt(row, "Mob_Inx");
        auto year = table.value().unsignedAt(row, "NS_Year");
        auto month = table.value().unsignedAt(row, "NS_Month");
        auto day = table.value().unsignedAt(row, "NS_Day");
        auto hour = table.value().unsignedAt(row, "NS_Hour");
        auto minute = table.value().unsignedAt(row, "NS_Minute");
        auto cycleHour = table.value().unsignedAt(row, "NS_CycleHour");
        auto lifeHour = table.value().unsignedAt(row, "NS_LifeHour");
        auto isMessage = table.value().unsignedAt(row, "NS_IsMsg");
        if (!mobIndex.ok() || !year.ok() || !month.ok() || !day.ok() || !hour.ok() ||
            !minute.ok() || !cycleHour.ok() || !lifeHour.ok() || !isMessage.ok()) {
            return Result<NpcScheduleCatalog>::Failure(
                "NpcSchedule.shn row " + std::to_string(row) + " cannot read native columns");
        }
        if (mobIndex.value().size() > 32U ||
            year.value() > std::numeric_limits<std::uint16_t>::max() ||
            month.value() > std::numeric_limits<std::uint8_t>::max() ||
            day.value() > std::numeric_limits<std::uint8_t>::max() ||
            hour.value() > std::numeric_limits<std::uint8_t>::max() ||
            minute.value() > std::numeric_limits<std::uint8_t>::max() ||
            cycleHour.value() > std::numeric_limits<std::uint16_t>::max() ||
            lifeHour.value() > std::numeric_limits<std::uint8_t>::max() ||
            isMessage.value() > 1U) {
            return Result<NpcScheduleCatalog>::Failure(
                "NpcSchedule.shn row " + std::to_string(row) + " exceeds native field width");
        }

        rows.push_back(NpcScheduleRecord{
            std::string(mobIndex.value()),
            static_cast<std::uint16_t>(year.value()),
            static_cast<std::uint8_t>(month.value()),
            static_cast<std::uint8_t>(day.value()),
            static_cast<std::uint8_t>(hour.value()),
            static_cast<std::uint8_t>(minute.value()),
            static_cast<std::uint16_t>(cycleHour.value()),
            static_cast<std::uint8_t>(lifeHour.value()),
            isMessage.value() != 0U,
        });
    }

    return Result<NpcScheduleCatalog>::Success(BuildForTesting(std::move(rows)));
}

}
