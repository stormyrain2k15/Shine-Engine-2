#include "Net/WinSockRuntime.h"
#include "TW2012/GameLogService/Config.h"
#include "TW2012/GameLogService/Server.h"

#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    try {
        const std::filesystem::path configPath =
            argc > 1 ? std::filesystem::path(argv[1])
                     : std::filesystem::path("config/tw2012-gamelog.toml");

        std::cerr << "[tw2012-gamelog-build] GL1-retail-oracle-capture\n" << std::flush;
        auto loaded = Shine::TW2012::GameLogService::LoadConfig(configPath);
        if (!loaded.ok()) {
            std::cerr << "TW2012 GameLog configuration error: " << loaded.error() << '\n';
            return 1;
        }
        const auto& config = loaded.value();

        Shine::Net::WinSockRuntime winsock;
        Shine::TW2012::GameLogService::Server server(config);

        std::cerr << "Shine TW2012 GameLog Shim\n"
                  << "  world: " << static_cast<unsigned>(config.worldId) << '\n'
                  << "  server id: " << static_cast<unsigned>(config.serverId) << '\n'
                  << "  S2S bind: " << config.bindAddress << ':' << config.port << '\n'
                  << "  policy: authenticate + heartbeat + capture unknown traffic\n"
                  << std::flush;

        server.Run();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Shine TW2012 GameLog fatal: " << ex.what() << '\n';
        return 1;
    }
}
