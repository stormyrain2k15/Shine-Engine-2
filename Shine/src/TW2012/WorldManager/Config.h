#pragma once

#include "Common/Result.h"

#include <cstdint>
#include <filesystem>
#include <string>

namespace Shine::TW2012::WorldManager {

enum class ClientProfile {
    TW2012,
    TAW2009,
    BrightKingdom2006,
    Shine2005,
    Ara2016,
};

[[nodiscard]] const char* ClientProfileName(ClientProfile profile) noexcept;

struct Config {
    std::string loginAddress{"127.0.0.1"};
    std::uint16_t loginWorldPort{9017};
    std::uint16_t loginS2SPort{9015};
    std::uint8_t worldId{0};
    std::uint8_t status{2};
    std::string playerBindAddress{"127.0.0.1"};
    std::string playerHost{"127.0.0.1"};
    std::uint16_t playerPort{9110};
    std::string characterHost{"127.0.0.1"};
    std::uint16_t characterPort{9100};
    std::string zoneHost{"127.0.0.1"};
    std::uint16_t zonePort{9120};
    std::string zoneServiceBindAddress{"127.0.0.1"};
    std::uint16_t zoneServicePort{9115};
    ClientProfile clientProfile{ClientProfile::TW2012};
    bool suppressGameTimeAck{false};
};

[[nodiscard]] Result<Config> LoadConfig(const std::filesystem::path& path);

}
