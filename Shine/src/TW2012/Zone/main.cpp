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

        std::cerr << "[tw2012-zone-build] RWM-MID-Field-bootstrap\n" << std::flush;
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
        std::cerr << "Shine TW2012 Zone\n"
                  << "  player bind: " << config.playerBindAddress << ':'
                  << config.playerPort << '\n'
                  << "  WMS bootstrap: proactive Zone(6)->WM(5) + MoePromise Instance Dungeon Field catalog\n"
                  << "  map source: Hero/World/Field.txt nation=Fiesta\n"
                  << "  player scope: WM character state + exact 238-byte MAP_LOGIN_ACK\n"
                  << "  checksum policy: enforced 30-file Sweet Alliance parity\n"
                  << std::flush;
        server.Run();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Shine TW2012 Zone fatal: " << ex.what() << '\n';
        return 1;
    }
}
