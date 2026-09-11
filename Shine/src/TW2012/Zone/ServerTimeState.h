#pragma once

#include "Protocol/TW2012/MiscPackets.h"

#include <mutex>
#include <optional>

namespace Shine::TW2012::Zone {

class ServerTimeState {
public:
    static ServerTimeState& Instance() {
        static ServerTimeState state;
        return state;
    }

    void Update(Protocol::TW2012::ServerTimeFields value) {
        std::scoped_lock lock(mutex_);
        value_ = value;
    }

    [[nodiscard]] std::optional<Protocol::TW2012::ServerTimeFields> Current() const {
        std::scoped_lock lock(mutex_);
        return value_;
    }

private:
    ServerTimeState() = default;

    mutable std::mutex mutex_;
    std::optional<Protocol::TW2012::ServerTimeFields> value_;
};

}
