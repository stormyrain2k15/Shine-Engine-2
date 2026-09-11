#include "launchoptions.h"

#include <cstddef>
#include <utility>

Shine::Result<LaunchOptions> ParseLaunchOptions(const std::vector<std::string>& args) {
    LaunchOptions options;

    for (std::size_t i = 1; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (arg == "-i" || arg == "-u") {
            if (i + 1 >= args.size() || args[i + 1].empty()) {
                return Shine::Result<LaunchOptions>::Failure(
                    "missing value for Fiesta launch switch " + arg);
            }

            const auto& value = args[++i];
            if (arg == "-i") {
                if (!options.loginHost.empty()) {
                    return Shine::Result<LaunchOptions>::Failure(
                        "duplicate Fiesta -i launch switch");
                }
                options.loginHost = value;
            } else {
                if (!options.username.empty()) {
                    return Shine::Result<LaunchOptions>::Failure(
                        "duplicate Fiesta -u launch switch");
                }
                options.username = value;
            }
            continue;
        }

        return Shine::Result<LaunchOptions>::Failure(
            "unknown Fiesta launch switch " + arg);
    }

    if (options.loginHost.empty()) {
        return Shine::Result<LaunchOptions>::Failure(
            "Fiesta launch requires -i <login-host>");
    }
    if (options.username.empty()) {
        return Shine::Result<LaunchOptions>::Failure(
            "Fiesta launch requires -u <username>");
    }

    return Shine::Result<LaunchOptions>::Success(std::move(options));
}
