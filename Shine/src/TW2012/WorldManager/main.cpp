#include "Net/WinSockRuntime.h"
#include "TW2012/WorldManager/CharacterServiceClient.h"
#include "TW2012/WorldManager/Config.h"
#include "TW2012/WorldManager/Server.h"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <thread>

int main(int argc, char** argv) {
    try {
        const std::filesystem::path configPath =
            argc > 1 ? std::filesystem::path(argv[1])
                     : std::filesystem::path("config/tw2012-worldmanager.toml");

        std::cerr << "[tw2012-wm-build] RWM-TAW2009-NATIVE-HANDOFF-20\n" << std::flush;
        std::cerr << "[tw2012-wm-startup] config load begin\n" << std::flush;
        auto loaded = Shine::TW2012::WorldManager::LoadConfig(configPath);
        if (!loaded.ok()) {
            std::cerr << "TW2012 WorldManager configuration error: "
                      << loaded.error() << '\n';
            return 1;
        }
        const auto& config = loaded.value();
        std::cerr << "[tw2012-wm-startup] config load complete\n" << std::flush;

        std::cerr << "[tw2012-wm-startup] Winsock init begin\n" << std::flush;
        Shine::Net::WinSockRuntime winsock;
        std::cerr << "[tw2012-wm-startup] Winsock init complete\n" << std::flush;

        Shine::TW2012::WorldManager::CharacterServiceClient characterService(
            config,
            [](const std::string& message) {
                std::cerr << "[tw2012-wm-char] " << message << '\n' << std::flush;
            });
        std::thread([&characterService]() { characterService.Run(); }).detach();

        std::cerr << "[tw2012-wm-startup] WorldManager server construct begin\n" << std::flush;
        Shine::TW2012::WorldManager::Server server(config, characterService);
        std::cerr << "[tw2012-wm-startup] WorldManager server construct complete\n" << std::flush;

        std::cerr << "Shine TW2012 WorldManager\n"
                  << "  world: " << static_cast<unsigned>(config.worldId) << '\n'
                  << "  Login control: " << config.loginAddress << ':'
                  << config.loginWorldPort << '\n'
                  << "  Character S2S: " << config.characterHost << ':'
                  << config.characterPort << '\n'
                  << "  player bind: " << config.playerBindAddress << ':'
                  << config.playerPort << '\n'
                  << "  player advertise: " << config.playerHost << ':'
                  << config.playerPort << '\n'
                  << "  zone handoff: " << config.zoneHost << ':'
                  << config.zonePort << '\n'
                  << "  client profile: " << Shine::TW2012::WorldManager::ClientProfileName(config.clientProfile) << '\n'
                  << "  handoff identity: per-player WM handle propagated through Character and Zone\n"
                  << "  registration identity: userReg=accountId, charReg=charNo (retail runtime contract)\n"
                  << "  client handoff bootstrap: 0x1003 -> 0x7032 -> 0x7033 -> 0x7034\n"
                  << "  client post-handoff replies: 0x7002->0x7003, 0x7004->0x7005, 0x700A->0x700B, 0x700C->0x700D, 0x700E->0x700F, 0x7C06->0x7C07\n"
                  << "  roster source: Character Service\n"
                  << "  create source: Character Service\n"
                  << "  diagnostic suppress GAMETIME_ACK: "
                  << (config.suppressGameTimeAck ? "yes" : "no") << '\n' << std::flush;
        server.Run();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Shine TW2012 WorldManager fatal: " << ex.what() << '\n';
        return 1;
    }
}
