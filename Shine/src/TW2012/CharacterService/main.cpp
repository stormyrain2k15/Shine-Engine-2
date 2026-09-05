#include "Net/WinSockRuntime.h"
#include "TW2012/CharacterService/Config.h"
#include "TW2012/CharacterService/Server.h"
#include "TW2012/CharacterService/SqlServerCharacterRepository.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    try {
        const std::filesystem::path configPath =
            argc > 1 ? std::filesystem::path(argv[1])
                     : std::filesystem::path("config/tw2012-character.toml");

        std::cerr << "[tw2012-char-build] Z4a1-character-state-sql-ordinal-fix\n" << std::flush;
        auto loaded = Shine::TW2012::CharacterService::LoadConfig(configPath);
        if (!loaded.ok()) {
            std::cerr << "TW2012 Character Service configuration error: "
                      << loaded.error() << '\n';
            return 1;
        }
        const auto& config = loaded.value();

        const char* connectionText = std::getenv("SHINE_SQL_CONNECTION");
        if (!connectionText || !*connectionText) {
            std::cerr << "TW2012 Character Service requires SHINE_SQL_CONNECTION\n";
            return 1;
        }

        Shine::Net::WinSockRuntime winsock;
        Shine::TW2012::CharacterService::SqlServerCharacterRepository characters(
            connectionText,
            [](const std::string& message) {
                std::cerr << "[tw2012-char-sql] " << message << '\n' << std::flush;
            });
        Shine::TW2012::CharacterService::Server server(config, characters);

        std::cerr << "Shine TW2012 Character Service\n"
                  << "  world: " << static_cast<unsigned>(config.worldId) << '\n'
                  << "  server id: " << static_cast<unsigned>(config.serverId) << '\n'
                  << "  S2S bind: " << config.bindAddress << ':' << config.port << '\n'
                  << "  roster/create DB: World00_Character\n"
                  << std::flush;

        server.Run();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Shine TW2012 Character Service fatal: " << ex.what() << '\n';
        return 1;
    }
}
