#pragma once

#include "Common/Result.h"
#include "launchoptions.h"

#include <string>

struct TwLoginIdentity {
    std::string username;
    std::string serial;
    std::string uid;
    std::string sid;
};

[[nodiscard]] Shine::Result<TwLoginIdentity> BuildTwLoginIdentity(
    const LaunchOptions& options);
