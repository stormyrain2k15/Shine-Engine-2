#pragma once

#include "Common/Result.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace Shine::TW2012::Login {
struct WorldConfig {
    std::uint8_t id{};
    std::string name;
    std::uint8_t status{};
};

struct Config {
    std::string bindAddress;
    std::uint16_t port{};
    std::string worldBindAddress{"127.0.0.1"};
    std::uint16_t worldPort{9015};
    std::string controlBindAddress{"127.0.0.1"};
    std::uint16_t controlPort{9017};
    std::string logLevel{"info"};
    std::string loginProcedure{"dbo.usp_User_loginGame_US"};
    std::vector<WorldConfig> worlds;
};

[[nodiscard]] Result<Config> LoadConfig(const std::filesystem::path& path);
}
