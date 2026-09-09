#pragma once

#include "Common/Result.h"

#include <cstdint>
#include <filesystem>
#include <string>

namespace Shine::TW2012::Zone {

struct Config {
    std::string playerBindAddress{"127.0.0.1"};
    std::uint16_t playerPort{9120};
    std::string worldManagerHost{"127.0.0.1"};
    std::uint16_t worldManagerPort{9115};
    std::string characterHost{"127.0.0.1"};
    std::uint16_t characterPort{9100};
    std::uint8_t worldId{0};
    std::uint8_t zoneId{0};
    std::string shnDataRoot{"../9Data/Hero"};
};

[[nodiscard]] Result<Config> LoadConfig(const std::filesystem::path& path);

}
