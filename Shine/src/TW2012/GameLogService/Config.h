#pragma once

#include "Common/Result.h"

#include <cstdint>
#include <filesystem>
#include <string>

namespace Shine::TW2012::GameLogService {

struct Config {
    std::string bindAddress{"127.0.0.1"};
    std::uint16_t port{9101};
    std::uint8_t worldId{0};
    std::uint8_t serverId{3};
};

[[nodiscard]] Result<Config> LoadConfig(const std::filesystem::path& path);

}
