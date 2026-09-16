#include "Net/WinSockRuntime.h"
#include "TW2012/Login/Config.h"
#include "TW2012/Login/Server.h"
#include "TW2012/Login/SqlServerAccountRepository.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    try {
        const std::filesystem::path configPath =
            argc > 1 ? std::filesystem::path(argv[1])
                     : std::filesystem::path("config/tw2012-login.toml");

        std::cerr << "[tw2012-login-build] RWM-TAW2009-NATIVE-HANDOFF-20\n" << std::flush;
        auto loaded = Shine::TW2012::Login::LoadConfig(configPath);
        if (!loaded.ok()) {
            std::cerr << "TW2012 Login configuration error: " << loaded.error() << '\n';
            return 1;
        }
        const auto& config = loaded.value();

        const char* connectionText = std::getenv("SHINE_SQL_CONNECTION");
        if (connectionText == nullptr || *connectionText == '\0') {
            std::cerr << "SHINE_SQL_CONNECTION is not set\n";
            return 1;
        }

        Shine::TW2012::Login::SqlServerAccountRepository accounts(
            connectionText,
            config.loginProcedure,
            [](const std::string& line) {
                std::cerr << "[tw2012-login] database: " << line << '\n';
            });
        Shine::Net::WinSockRuntime winsock;
        Shine::TW2012::Login::Server server(config, accounts);

        std::cout << "Shine TW2012 Login\n"
                  << "  client bind: " << config.bindAddress << ':' << config.port << '\n'
                  << "  native WM S2S: " << config.worldBindAddress << ':' << config.worldPort << '\n'
                  << "  reconstructed WM control: " << config.controlBindAddress << ':' << config.controlPort << '\n'
                  << "  worlds: " << config.worlds.size() << '\n'
                  << "  login procedure: " << config.loginProcedure << '\n'
                  << std::flush;
        server.Run();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Shine TW2012 Login fatal: " << ex.what() << '\n';
        return 1;
    }
}
