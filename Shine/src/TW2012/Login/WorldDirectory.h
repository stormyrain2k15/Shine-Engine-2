#pragma once

#include "Protocol/TW2012/LoginPackets.h"

#include <algorithm>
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

private:
    mutable std::mutex mutex_;
    std::vector<Protocol::TW2012::WorldEntry> worlds_;
};
}
