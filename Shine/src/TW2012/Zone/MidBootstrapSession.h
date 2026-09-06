#pragma once

#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/MidPackets.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace Shine::TW2012::Zone {

// The TW2012 Zone service opens four parallel S2S sessions to WorldManager
// during startup. Healthy retail WM logs show all four carrying the same
// world/zone identity before the Zone enters normal service operation.
inline constexpr std::size_t kRetailWorldManagerSessionCount = 4;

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
