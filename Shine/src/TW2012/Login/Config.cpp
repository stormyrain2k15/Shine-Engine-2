#include "TW2012/Login/Config.h"

#include <charconv>
#include <fstream>
#include <optional>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace Shine::TW2012::Login {
namespace {
std::string_view Trim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::string_view StripComment(std::string_view line) {
    bool quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '"' && (i == 0 || line[i - 1] != '\\')) quoted = !quoted;
        if (line[i] == '#' && !quoted) return line.substr(0, i);
    }
    return line;
}

Result<std::string> ParseString(std::string_view text) {
    text = Trim(text);
    if (text.size() < 2 || text.front() != '"' || text.back() != '"') {
        return Result<std::string>::Failure("expected quoted string");
    }
    std::string value;
    value.reserve(text.size() - 2);
    for (std::size_t i = 1; i + 1 < text.size(); ++i) {
        if (text[i] == '\\') {
            if (i + 2 >= text.size()) return Result<std::string>::Failure("invalid string escape");
            const char escaped = text[++i];
            if (escaped == '"' || escaped == '\\') value.push_back(escaped);
            else return Result<std::string>::Failure("unsupported string escape");
        } else {
            value.push_back(text[i]);
        }
    }
    return Result<std::string>::Success(std::move(value));
}

Result<unsigned> ParseUnsigned(std::string_view text) {
    text = Trim(text);
    unsigned value = 0;
    const auto* begin = text.data();
    const auto* end = begin + text.size();
    const auto parsed = std::from_chars(begin, end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        return Result<unsigned>::Failure("expected unsigned integer");
    }
    return Result<unsigned>::Success(value);
}

Result<std::pair<std::string_view, std::string_view>> SplitAssignment(std::string_view line) {
    const auto equals = line.find('=');
    if (equals == std::string_view::npos) {
        return Result<std::pair<std::string_view, std::string_view>>::Failure("expected key = value");
    }
    auto key = Trim(line.substr(0, equals));
    auto value = Trim(line.substr(equals + 1));
    if (key.empty() || value.empty()) {
        return Result<std::pair<std::string_view, std::string_view>>::Failure("expected key = value");
    }
    return Result<std::pair<std::string_view, std::string_view>>::Success({key, value});
}

struct PendingWorld {
    std::optional<unsigned> id;
    std::optional<std::string> name;
    std::optional<unsigned> status;
};

Result<WorldConfig> FinishWorld(const PendingWorld& pending) {
    if (!pending.id || !pending.name || !pending.status) {
        return Result<WorldConfig>::Failure("world requires id, name, and status");
    }
    if (*pending.id > 255U || *pending.status > 255U) {
        return Result<WorldConfig>::Failure("world id/status must fit in one byte");
    }
    if (pending.name->empty() || pending.name->size() > 16U) {
        return Result<WorldConfig>::Failure("world name must be 1..16 bytes");
    }
    return Result<WorldConfig>::Success(WorldConfig{
        static_cast<std::uint8_t>(*pending.id),
        *pending.name,
        static_cast<std::uint8_t>(*pending.status)});
}

Result<Config> Fail(std::size_t line, std::string message) {
    return Result<Config>::Failure("line " + std::to_string(line) + ": " + std::move(message));
}
}

Result<Config> LoadConfig(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) return Result<Config>::Failure("cannot open TW2012 login config: " + path.string());

    Config config;
    bool haveBindAddress = false;
    bool havePort = false;
    bool haveWorldBindAddress = false;
    bool haveWorldPort = false;
    bool haveControlBindAddress = false;
    bool haveControlPort = false;
    bool haveLoginProcedure = false;
    bool inWorld = false;
    PendingWorld pending;
    std::unordered_set<unsigned> worldIds;

    auto finishWorld = [&]() -> Result<WorldConfig> {
        auto finished = FinishWorld(pending);
        if (!finished.ok()) return finished;
        if (!worldIds.insert(finished.value().id).second) {
            return Result<WorldConfig>::Failure("duplicate world id");
        }
        return finished;
    };

    std::string raw;
    std::size_t lineNumber = 0;
    while (std::getline(input, raw)) {
        ++lineNumber;
        auto line = Trim(StripComment(raw));
        if (line.empty()) continue;

        if (line == "[[world]]") {
            if (inWorld) {
                auto finished = finishWorld();
                if (!finished.ok()) return Fail(lineNumber, finished.error());
                config.worlds.push_back(std::move(finished).value());
            }
            inWorld = true;
            pending = {};
            continue;
        }

        const auto assignment = SplitAssignment(line);
        if (!assignment.ok()) return Fail(lineNumber, assignment.error());
        const auto [key, value] = assignment.value();

        if (!inWorld) {
            if (key == "bind_address") {
                if (haveBindAddress) return Fail(lineNumber, "duplicate bind_address");
                auto parsed = ParseString(value);
                if (!parsed.ok() || parsed.value().empty()) return Fail(lineNumber, "invalid bind_address");
                config.bindAddress = std::move(parsed).value();
                haveBindAddress = true;
            } else if (key == "port") {
                if (havePort) return Fail(lineNumber, "duplicate port");
                auto parsed = ParseUnsigned(value);
                if (!parsed.ok() || parsed.value() == 0 || parsed.value() > 65535U) {
                    return Fail(lineNumber, "port must be 1..65535");
                }
                config.port = static_cast<std::uint16_t>(parsed.value());
                havePort = true;
            } else if (key == "world_bind_address") {
                if (haveWorldBindAddress) return Fail(lineNumber, "duplicate world_bind_address");
                auto parsed = ParseString(value);
                if (!parsed.ok() || parsed.value().empty()) return Fail(lineNumber, "invalid world_bind_address");
                config.worldBindAddress = std::move(parsed).value();
                haveWorldBindAddress = true;
            } else if (key == "world_port") {
                if (haveWorldPort) return Fail(lineNumber, "duplicate world_port");
                auto parsed = ParseUnsigned(value);
                if (!parsed.ok() || parsed.value() == 0 || parsed.value() > 65535U) {
                    return Fail(lineNumber, "world_port must be 1..65535");
                }
                config.worldPort = static_cast<std::uint16_t>(parsed.value());
                haveWorldPort = true;
            } else if (key == "control_bind_address") {
                if (haveControlBindAddress) return Fail(lineNumber, "duplicate control_bind_address");
                auto parsed = ParseString(value);
                if (!parsed.ok() || parsed.value().empty()) return Fail(lineNumber, "invalid control_bind_address");
                config.controlBindAddress = std::move(parsed).value();
                haveControlBindAddress = true;
            } else if (key == "control_port") {
                if (haveControlPort) return Fail(lineNumber, "duplicate control_port");
                auto parsed = ParseUnsigned(value);
                if (!parsed.ok() || parsed.value() == 0 || parsed.value() > 65535U) {
                    return Fail(lineNumber, "control_port must be 1..65535");
                }
                config.controlPort = static_cast<std::uint16_t>(parsed.value());
                haveControlPort = true;
            } else if (key == "log_level") {
                auto parsed = ParseString(value);
                if (!parsed.ok() || parsed.value().empty()) return Fail(lineNumber, "invalid log_level");
                config.logLevel = std::move(parsed).value();
            } else if (key == "login_procedure") {
                if (haveLoginProcedure) return Fail(lineNumber, "duplicate login_procedure");
                auto parsed = ParseString(value);
                if (!parsed.ok() || parsed.value().empty()) return Fail(lineNumber, "invalid login_procedure");
                config.loginProcedure = std::move(parsed).value();
                haveLoginProcedure = true;
            } else {
                return Fail(lineNumber, "unknown TW2012 login setting");
            }
        } else {
            if (key == "id") {
                if (pending.id) return Fail(lineNumber, "duplicate world id field");
                auto parsed = ParseUnsigned(value);
                if (!parsed.ok()) return Fail(lineNumber, parsed.error());
                pending.id = parsed.value();
            } else if (key == "name") {
                if (pending.name) return Fail(lineNumber, "duplicate world name field");
                auto parsed = ParseString(value);
                if (!parsed.ok()) return Fail(lineNumber, parsed.error());
                pending.name = std::move(parsed).value();
            } else if (key == "status") {
                if (pending.status) return Fail(lineNumber, "duplicate world status field");
                auto parsed = ParseUnsigned(value);
                if (!parsed.ok()) return Fail(lineNumber, parsed.error());
                pending.status = parsed.value();
            } else {
                return Fail(lineNumber, "unknown world setting");
            }
        }
    }

    if (inWorld) {
        auto finished = finishWorld();
        if (!finished.ok()) return Result<Config>::Failure(finished.error());
        config.worlds.push_back(std::move(finished).value());
    }

    if (!haveBindAddress) return Result<Config>::Failure("missing bind_address");
    if (!havePort) return Result<Config>::Failure("missing port");
    if (config.worlds.empty()) return Result<Config>::Failure("at least one world is required");
    return Result<Config>::Success(std::move(config));
}
}
