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

        std::cerr << "[tw2012-zone-build] RWM-LEGACY-MAPLOGIN-18\n" << std::flush;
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
                  << "  WMS bootstrap: 4 persistent retail channels + map registration + MID Field catalog\n"
                  << "  WMS player handoff: 0x104B/0x101C routed through persistent retail channel fanout\n"
                  << "  map source: Hero/World/Field.txt nation=Fiesta\n"
                  << "  player scope: retail WM character state + pre-1802 bootstrap + exact 238-byte MAP_LOGIN_ACK\n"
                  << "  checksum policy: TW2012 30-file parity; legacy 18-byte map login has no checksum block\n"
                  << std::flush;
        server.Run();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Shine TW2012 Zone fatal: " << ex.what() << '\n';
        return 1;
    }
}
