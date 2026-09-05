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

        std::cerr << "[tw2012-zone-build] Z4a-character-state-return\n" << std::flush;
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
        std::cerr << "Shine TW2012 Zone Z4a\n"
                  << "  player bind: " << config.playerBindAddress << ':'
                  << config.playerPort << '\n'
                  << "  scope: SHN parity + WM character-state return\n"
                  << "  checksum policy: enforced 30-file Sweet Alliance parity\n"
                  << "  MAP_LOGIN response: stop after 0x101D; exact 0x1802 deferred\n"
                  << std::flush;
        server.Run();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Shine TW2012 Zone fatal: " << ex.what() << '\n';
        return 1;
    }
}
