#pragma once

#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/MidPackets.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace Shine::TW2012::Zone {

class MidBootstrapSession {
public:
    MidBootstrapSession(
        std::uint8_t worldId,
        std::uint8_t zoneId,
        std::vector<Protocol::TW2012::MidMapInfo> localMaps = {});

    [[nodiscard]] Result<Protocol::Frame> OnReady(const Protocol::Frame& ready);
    [[nodiscard]] Result<std::optional<Protocol::Frame>> OnFrame(const Protocol::Frame& frame);

    [[nodiscard]] bool authenticated() const noexcept { return authenticated_; }

private:
    std::uint8_t worldId_{};
    std::uint8_t zoneId_{};
    bool readySeen_{};
    bool authenticated_{};
    std::vector<Protocol::TW2012::MidMapInfo> localMaps_;
};

}
