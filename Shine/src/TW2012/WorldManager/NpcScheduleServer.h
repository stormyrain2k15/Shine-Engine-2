#pragma once

#include "Common/Result.h"
#include "TW2012/Data/NpcScheduleCatalog.h"

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace Shine::TW2012::WorldManager {

enum class NpcScheduleTransitionKind : std::uint8_t {
    StandStart,
    StandEnd,
};

struct NpcScheduleTransition {
    NpcScheduleTransitionKind kind{NpcScheduleTransitionKind::StandStart};
    std::string mobIndex;
    bool notifyClients{};
};

struct NpcScheduleRuntimeInfo {
    std::string mobIndex;
    bool standing{};
    std::time_t startTime{};
    std::time_t endTime{};
    std::uint16_t cycleHour{};
    std::uint8_t lifeHour{};
    bool isMessage{};
};

class NpcScheduleServer {
public:
    [[nodiscard]] static Result<NpcScheduleServer> Initialize(
        const Data::NpcScheduleCatalog& catalog,
        std::time_t now);
    [[nodiscard]] static NpcScheduleServer BuildForTesting(
        std::vector<NpcScheduleRuntimeInfo> rows);

    [[nodiscard]] std::vector<NpcScheduleTransition> Process(std::time_t now);
    [[nodiscard]] std::vector<NpcScheduleTransition> ActiveStateForZone() const;
    [[nodiscard]] const std::vector<NpcScheduleRuntimeInfo>& rows() const noexcept { return rows_; }

private:
    static std::time_t AdvanceLocalHours(std::time_t value, unsigned hours);
    static std::time_t MakeStartTime(const Data::NpcScheduleRecord& row);

    std::vector<NpcScheduleRuntimeInfo> rows_;
};

}
