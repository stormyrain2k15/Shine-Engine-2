#pragma once

#include "Common/Result.h"

#include <cstdint>
#include <string>
#include <vector>

inline constexpr std::uint16_t kTw2012LoginPort = 9010;

struct LaunchOptions {
    std::string loginHost;
    std::uint16_t loginPort{kTw2012LoginPort};
    std::string username;
};

[[nodiscard]] Shine::Result<LaunchOptions> ParseLaunchOptions(
    const std::vector<std::string>& args);
