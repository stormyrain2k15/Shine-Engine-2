#pragma once

#include "Protocol/TW2012/MidPackets.h"
#include "TW2012/Zone/Config.h"

#include <atomic>
#include <vector>

namespace Shine::TW2012::Zone {

class WorldManagerBootstrapClient {
public:
    explicit WorldManagerBootstrapClient(
        const Config& config,
        std::vector<Protocol::TW2012::MidMapInfo> localMidMaps = {});

    void Start();

private:
    Config config_;
    std::vector<Protocol::TW2012::MidMapInfo> localMidMaps_;
    std::atomic_bool started_{false};
};

}
