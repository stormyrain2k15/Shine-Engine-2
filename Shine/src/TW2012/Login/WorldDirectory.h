#pragma once

#include "Protocol/TW2012/LoginPackets.h"

#include <algorithm>
#include <cstdint>
#include <mutex>
#include <utility>
#include <vector>

namespace Shine::TW2012::Login {
class WorldDirectory {
public:
    explicit WorldDirectory(std::vector<Protocol::TW2012::WorldEntry> worlds)
        : worlds_(std::move(worlds)) {
        for (auto& world : worlds_) {
            world.status = Protocol::TW2012::WorldStatus::Offline;
        }
    }

    [[nodiscard]] std::vector<Protocol::TW2012::WorldEntry> snapshot() const {
        std::lock_guard lock(mutex_);
        return worlds_;
    }

    bool SetStatus(std::uint8_t worldId, Protocol::TW2012::WorldStatus status) {
        std::lock_guard lock(mutex_);
        const auto it = std::find_if(worlds_.begin(), worlds_.end(),
            [worldId](const auto& world) { return world.id == worldId; });
        if (it == worlds_.end()) return false;
        it->status = status;
        return true;
    }

    bool ApplyUserCount(
        std::uint8_t worldId,
        std::uint16_t currentUsers,
        std::uint16_t maxUsers) {
        std::lock_guard lock(mutex_);
        const auto it = std::find_if(worlds_.begin(), worlds_.end(),
            [worldId](const auto& world) { return world.id == worldId; });
        if (it == worlds_.end()) return false;

        if (maxUsers == 0) {
            it->status = Protocol::TW2012::WorldStatus::Offline;
            return true;
        }

        // Retail Login maps current/max through a configurable 12-byte
        // LOGIN_USER_RATABLE. Its five percentage thresholds are not yet
        // recovered. A non-zero capacity proves the WM is live; preserve the
        // lowest known live bucket until that rate table is reconstructed.
        (void)currentUsers;
        it->status = Protocol::TW2012::WorldStatus::Low;
        return true;
    }

private:
    mutable std::mutex mutex_;
    std::vector<Protocol::TW2012::WorldEntry> worlds_;
};
}
