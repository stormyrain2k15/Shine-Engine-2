#include "TW2012/WorldManager/NpcScheduleServer.h"

#include <utility>

namespace Shine::TW2012::WorldManager {
namespace {

std::tm LocalTime(std::time_t value) {
    std::tm result{};
#ifdef _WIN32
    localtime_s(&result, &value);
#else
    localtime_r(&value, &result);
#endif
    return result;
}

}

NpcScheduleServer NpcScheduleServer::BuildForTesting(
    std::vector<NpcScheduleRuntimeInfo> rows) {
    NpcScheduleServer server;
    server.rows_ = std::move(rows);
    return server;
}

std::time_t NpcScheduleServer::AdvanceLocalHours(std::time_t value, unsigned hours) {
    auto local = LocalTime(value);
    local.tm_hour += static_cast<int>(hours);
    return std::mktime(&local);
}

std::time_t NpcScheduleServer::MakeStartTime(const Data::NpcScheduleRecord& row) {
    std::tm local{};
    local.tm_year = static_cast<int>(row.year) - 1900;
    local.tm_mon = static_cast<int>(row.month) - 1;
    local.tm_mday = static_cast<int>(row.day);
    local.tm_hour = static_cast<int>(row.hour);
    local.tm_min = static_cast<int>(row.minute);
    local.tm_sec = 0;
    local.tm_isdst = -1;
    return std::mktime(&local);
}

Result<NpcScheduleServer> NpcScheduleServer::Initialize(
    const Data::NpcScheduleCatalog& catalog,
    std::time_t now) {
    std::vector<NpcScheduleRuntimeInfo> rows;
    rows.reserve(catalog.rows().size());

    for (const auto& source : catalog.rows()) {
        if (source.cycleHour == 0U) {
            return Result<NpcScheduleServer>::Failure(
                "NpcSchedule cycle hour is zero for " + source.mobIndex);
        }

        auto start = MakeStartTime(source);
        if (start == static_cast<std::time_t>(-1)) {
            return Result<NpcScheduleServer>::Failure(
                "NpcSchedule start time cannot be represented for " + source.mobIndex);
        }
        auto end = AdvanceLocalHours(start, source.lifeHour);
        if (end == static_cast<std::time_t>(-1)) {
            return Result<NpcScheduleServer>::Failure(
                "NpcSchedule end time cannot be represented for " + source.mobIndex);
        }

        // CN2012 enss_InitNpcScheduleInfo repeatedly rolls a fully expired
        // window forward by NS_CycleHour, recomputing the lifetime end from
        // the new local start. If now lands inside a window, it is preserved
        // so the first enss_Process tick can issue StandStart.
        while (now >= end) {
            start = AdvanceLocalHours(start, source.cycleHour);
            end = AdvanceLocalHours(start, source.lifeHour);
            if (start == static_cast<std::time_t>(-1) || end == static_cast<std::time_t>(-1)) {
                return Result<NpcScheduleServer>::Failure(
                    "NpcSchedule cycle time cannot be represented for " + source.mobIndex);
            }
        }

        rows.push_back(NpcScheduleRuntimeInfo{
            source.mobIndex,
            false,
            start,
            end,
            source.cycleHour,
            source.lifeHour,
            source.isMessage,
        });
    }

    return Result<NpcScheduleServer>::Success(BuildForTesting(std::move(rows)));
}

std::vector<NpcScheduleTransition> NpcScheduleServer::Process(std::time_t now) {
    std::vector<NpcScheduleTransition> transitions;

    for (auto& row : rows_) {
        // Native enss_Process calls StandStart first and StandEnd second for
        // every row, including a delayed tick that has passed both boundaries.
        if (!row.standing && now >= row.startTime) {
            row.standing = true;
            transitions.push_back(NpcScheduleTransition{
                NpcScheduleTransitionKind::StandStart, row.mobIndex, row.isMessage});
        }

        if (row.standing && now >= row.endTime) {
            row.standing = false;
            transitions.push_back(NpcScheduleTransition{
                NpcScheduleTransitionKind::StandEnd, row.mobIndex, row.isMessage});

            // CN2012 StandEnd advances until the next start is strictly after
            // the current clock, then derives the next end from NS_LifeHour.
            do {
                row.startTime = AdvanceLocalHours(row.startTime, row.cycleHour);
            } while (now >= row.startTime);
            row.endTime = AdvanceLocalHours(row.startTime, row.lifeHour);
        }
    }

    return transitions;
}

std::vector<NpcScheduleTransition> NpcScheduleServer::ActiveStateForZone() const {
    std::vector<NpcScheduleTransition> active;
    for (const auto& row : rows_) {
        if (!row.standing) continue;
        active.push_back(NpcScheduleTransition{
            NpcScheduleTransitionKind::StandStart, row.mobIndex, false});
    }
    return active;
}

}
