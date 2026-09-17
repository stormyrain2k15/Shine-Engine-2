#include "TW2012/WorldManager/Config.h"

#include <charconv>
#include <fstream>
#include <string_view>

namespace Shine::TW2012::WorldManager {
namespace {
std::string_view Trim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

Result<std::string> ParseString(std::string_view text) {
    text = Trim(text);
    if (text.size() < 2 || text.front() != '"' || text.back() != '"') {
        return Result<std::string>::Failure("expected quoted string");
    }
    return Result<std::string>::Success(std::string(text.substr(1, text.size() - 2)));
}

Result<unsigned> ParseUnsigned(std::string_view text) {
    text = Trim(text);
    unsigned value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()) {
        return Result<unsigned>::Failure("expected unsigned integer");
    }
    return Result<unsigned>::Success(value);
}
}

const char* ClientProfileName(ClientProfile profile) noexcept {
    switch (profile) {
    case ClientProfile::TW2012:
        return "tw2012";
    case ClientProfile::TAW2009:
        return "taw2009";
    case ClientProfile::BrightKingdom2006:
        return "bk2006";
    case ClientProfile::Shine2005:
        return "shine2005";
    case ClientProfile::Ara2016:
        return "ara2016";
    }
    return "unknown";
}

Result<Config> LoadConfig(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) {
        return Result<Config>::Failure("cannot open TW2012 WorldManager config: " + path.string());
    }

    Config config;
    std::string raw;
    std::size_t lineNumber = 0;
    while (std::getline(input, raw)) {
        ++lineNumber;
        auto line = Trim(raw);
        if (line.empty() || line.front() == '#') continue;
        const auto comment = line.find('#');
        if (comment != std::string_view::npos) line = Trim(line.substr(0, comment));
        const auto equals = line.find('=');
        if (equals == std::string_view::npos) {
            return Result<Config>::Failure("line " + std::to_string(lineNumber) + ": expected key = value");
        }
        const auto key = Trim(line.substr(0, equals));
        const auto value = Trim(line.substr(equals + 1));

        auto setString = [&](std::string& destination) -> bool {
            auto parsed = ParseString(value);
            if (!parsed.ok() || parsed.value().empty()) return false;
            destination = std::move(parsed).value();
            return true;
        };
        auto parseNumber = [&]() { return ParseUnsigned(value); };

        if (key == "login_address") {
            if (!setString(config.loginAddress)) return Result<Config>::Failure("invalid login_address");
        } else if (key == "login_world_port") {
            auto parsed = parseNumber();
            if (!parsed.ok() || parsed.value() == 0 || parsed.value() > 65535U) return Result<Config>::Failure("invalid login_world_port");
            config.loginWorldPort = static_cast<std::uint16_t>(parsed.value());
        } else if (key == "login_s2s_port") {
            auto parsed = parseNumber();
            if (!parsed.ok() || parsed.value() == 0 || parsed.value() > 65535U) return Result<Config>::Failure("invalid login_s2s_port");
            config.loginS2SPort = static_cast<std::uint16_t>(parsed.value());
        } else if (key == "world_id") {
            auto parsed = parseNumber();
            if (!parsed.ok() || parsed.value() > 255U) return Result<Config>::Failure("invalid world_id");
            config.worldId = static_cast<std::uint8_t>(parsed.value());
        } else if (key == "status") {
            auto parsed = parseNumber();
            if (!parsed.ok() || parsed.value() > 255U) return Result<Config>::Failure("invalid status");
            config.status = static_cast<std::uint8_t>(parsed.value());
        } else if (key == "player_bind_address") {
            if (!setString(config.playerBindAddress)) return Result<Config>::Failure("invalid player_bind_address");
        } else if (key == "player_host") {
            if (!setString(config.playerHost) || config.playerHost.size() > 16) return Result<Config>::Failure("invalid player_host");
        } else if (key == "player_port") {
            auto parsed = parseNumber();
            if (!parsed.ok() || parsed.value() == 0 || parsed.value() > 65535U) return Result<Config>::Failure("invalid player_port");
            config.playerPort = static_cast<std::uint16_t>(parsed.value());
        } else if (key == "character_host") {
            if (!setString(config.characterHost)) return Result<Config>::Failure("invalid character_host");
        } else if (key == "character_port") {
            auto parsed = parseNumber();
            if (!parsed.ok() || parsed.value() == 0 || parsed.value() > 65535U) return Result<Config>::Failure("invalid character_port");
            config.characterPort = static_cast<std::uint16_t>(parsed.value());
        } else if (key == "zone_host") {
            if (!setString(config.zoneHost) || config.zoneHost.size() > 16) return Result<Config>::Failure("invalid zone_host");
        } else if (key == "zone_port") {
            auto parsed = parseNumber();
            if (!parsed.ok() || parsed.value() == 0 || parsed.value() > 65535U) return Result<Config>::Failure("invalid zone_port");
            config.zonePort = static_cast<std::uint16_t>(parsed.value());
        } else if (key == "zone_service_bind_address") {
            if (!setString(config.zoneServiceBindAddress)) return Result<Config>::Failure("invalid zone_service_bind_address");
        } else if (key == "zone_service_port") {
            auto parsed = parseNumber();
            if (!parsed.ok() || parsed.value() == 0 || parsed.value() > 65535U) return Result<Config>::Failure("invalid zone_service_port");
            config.zoneServicePort = static_cast<std::uint16_t>(parsed.value());
        } else if (key == "client_profile") {
            auto parsed = ParseString(value);
            if (!parsed.ok()) return Result<Config>::Failure("invalid client_profile");
            if (parsed.value() == "tw2012") {
                config.clientProfile = ClientProfile::TW2012;
            } else if (parsed.value() == "taw2009") {
                config.clientProfile = ClientProfile::TAW2009;
            } else if (parsed.value() == "bk2006") {
                config.clientProfile = ClientProfile::BrightKingdom2006;
            } else if (parsed.value() == "shine2005") {
                config.clientProfile = ClientProfile::Shine2005;
            } else if (parsed.value() == "ara2016") {
                config.clientProfile = ClientProfile::Ara2016;
            } else {
                return Result<Config>::Failure("invalid client_profile: expected tw2012, taw2009, bk2006, shine2005, or ara2016");
            }
        } else if (key == "diagnostic_suppress_gametime_ack") {
            auto parsed = parseNumber();
            if (!parsed.ok() || parsed.value() > 1U) return Result<Config>::Failure("invalid diagnostic_suppress_gametime_ack");
            config.suppressGameTimeAck = parsed.value() != 0;
        } else {
            return Result<Config>::Failure("unknown TW2012 WorldManager setting: " + std::string(key));
        }
    }
    return Result<Config>::Success(std::move(config));
}

}
