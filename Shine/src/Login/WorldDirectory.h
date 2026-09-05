#pragma once

#include "Protocol/TW2012/LoginPackets.h"

#include <span>
#include <utility>
#include <vector>

namespace Shine::Login {

class WorldDirectory {
public:
    explicit WorldDirectory(std::vector<Protocol::TW2012::WorldEntry> worlds)
        : worlds_(std::move(worlds)) {}

    [[nodiscard]] std::span<const Protocol::TW2012::WorldEntry> worlds() const noexcept {
        return worlds_;
    }

private:
    std::vector<Protocol::TW2012::WorldEntry> worlds_;
};

}
