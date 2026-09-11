#pragma once

#include "Common/Result.h"

#include <string>
#include <vector>

struct LaunchOptions {
    std::string loginHost;
    std::string username;
};

[[nodiscard]] Shine::Result<LaunchOptions> ParseLaunchOptions(
    const std::vector<std::string>& args);
