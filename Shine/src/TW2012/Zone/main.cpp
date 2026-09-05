#include "Net/WinSockRuntime.h"
#include "TW2012/Zone/Config.h"
#include "TW2012/Zone/Server.h"

#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    try {
        const std::filesystem::path configPath =
            argc > 1 ? std::filesystem::path(argv[1])
                     : std::filesystem::path("config/tw2012-zone.toml");

        std::cerr << "[tw2012-zone-build] Z2-map-login-request\n" << std::flush;
        std::cerr << "[tw2012-zone-startup] config load begin\n" << std::flush;
        auto loaded = Shine::TW2012::Zone::LoadConfig(configPath);
        if (!loaded.ok()) {
            std::cerr << "TW2012 Zone configuration error: "
                      << loaded.error() << '\n';
            return 1;
        }
        const auto& config = loaded.value();
        std::cerr << "[tw2012-zone-startup] config load complete\n" << std::flush;

        std::cerr << "[tw2012-zone-startup] Winsock init begin\n" << std::flush;
        Shine::Net::WinSockRuntime winsock;
        std::cerr << "[tw2012-zone-startup] Winsock init complete\n" << std::flush;

        Shine::TW2012::Zone::Server server(config);
        std::cerr << "Shine TW2012 Zone Z2\n"
                  << "  player bind: " << config.playerBindAddress << ':'
                  << config.playerPort << '\n'
                  << "  scope: proactive seed/cipher + exact MAP_LOGIN_REQ parser\n"
                  << "  checksum policy: preserve and ignore legacy integrity gate\n"
                  << "  MAP_LOGIN response: intentionally not implemented in Z2\n"
                  << std::flush;
        server.Run();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Shine TW2012 Zone fatal: " << ex.what() << '\n';
        return 1;
    }
}
