#include "TW2012/CharacterService/Config.h"

#include <charconv>
#include <fstream>
#include <string_view>

namespace Shine::TW2012::CharacterService {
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

Result<Config> LoadConfig(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) {
        return Result<Config>::Failure("cannot open TW2012 Character Service config: " + path.string());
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

        if (key == "bind_address") {
            auto parsed = ParseString(value);
            if (!parsed.ok() || parsed.value().empty()) return Result<Config>::Failure("invalid bind_address");
            config.bindAddress = std::move(parsed).value();
        } else if (key == "port") {
            auto parsed = ParseUnsigned(value);
            if (!parsed.ok() || parsed.value() == 0 || parsed.value() > 65535U) return Result<Config>::Failure("invalid port");
            config.port = static_cast<std::uint16_t>(parsed.value());
        } else if (key == "world_id") {
            auto parsed = ParseUnsigned(value);
            if (!parsed.ok() || parsed.value() > 255U) return Result<Config>::Failure("invalid world_id");
            config.worldId = static_cast<std::uint8_t>(parsed.value());
        } else if (key == "server_id") {
            auto parsed = ParseUnsigned(value);
            if (!parsed.ok() || parsed.value() > 255U) return Result<Config>::Failure("invalid server_id");
            config.serverId = static_cast<std::uint8_t>(parsed.value());
        } else {
            return Result<Config>::Failure("unknown TW2012 Character Service setting: " + std::string(key));
        }
    }

    return Result<Config>::Success(std::move(config));
}

}
