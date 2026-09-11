#pragma once

#include "Common/Result.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "launchoptions.h"

[[nodiscard]] Shine::Result<Shine::Protocol::TW2012::TwLoginIdentity> BuildTwLoginIdentity(
    const LaunchOptions& options);
