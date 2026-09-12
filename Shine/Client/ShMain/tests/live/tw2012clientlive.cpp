#include "accountframework.h"
#include "launchoptions.h"
#include "loginworldnetframework.h"
#include "twloginidentity.h"

#include "Net/TcpClient.h"
#include "Net/TcpConnection.h"
#include "Net/WinSockRuntime.h"

#include <iostream>
#include <string>
#include <vector>

Shine::Result<WorldTransfer> RunLogin(
    const LaunchOptions& options,
    const Shine::Protocol::TW2012::TwLoginIdentity& identity);

int main(int argc, char** argv) {
    std::vector<std::string> args;
    args.reserve(static_cast<std::size_t>(argc));
    for (int i = 0; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }

    const auto options = ParseLaunchOptions(args);
    if (!options.ok()) {
        std::cerr << options.error() << '\n';
        return 2;
    }

    const auto identity = BuildTwLoginIdentity(options.value());
    if (!identity.ok()) {
        std::cerr << identity.error() << '\n';
        return 2;
    }

    try {
        Shine::Net::WinSockRuntime winsock;
        const auto transfer = RunLogin(options.value(), identity.value());
        if (!transfer.ok()) {
            std::cerr << transfer.error() << '\n';
            return 1;
        }
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << '\n';
        return 1;
    }

    return 0;
}
