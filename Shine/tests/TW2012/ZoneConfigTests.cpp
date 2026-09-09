#include "TestSupport.h"
#include "TW2012/Zone/Config.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace {
std::filesystem::path WriteConfig(std::string_view text, std::string_view name) {
    auto path = std::filesystem::temp_directory_path() / std::string(name);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
    return path;
}
}

int main() {
    using Shine::TW2012::Zone::LoadConfig;

    auto goodPath = WriteConfig(
        "player_bind_address = \"127.0.0.1\"\n"
        "player_port = 9120\n"
        "world_manager_host = \"127.0.0.1\"\n"
        "world_manager_port = 9115\n"
        "character_host = \"127.0.0.2\"\n"
        "character_port = 9101\n"
        "world_id = 0\n"
        "zone_id = 0\n"
        "shn_data_root = \"../9Data/Hero\"\n",
        "shine-tw2012-zone-good.toml");
    auto good = LoadConfig(goodPath);
    CHECK(good.ok());
    if (good.ok()) {
        CHECK(good.value().playerBindAddress == "127.0.0.1");
        CHECK(good.value().playerPort == 9120);
        CHECK(good.value().worldManagerHost == "127.0.0.1");
        CHECK(good.value().worldManagerPort == 9115);
        CHECK(good.value().characterHost == "127.0.0.2");
        CHECK(good.value().characterPort == 9101);
        CHECK(good.value().worldId == 0);
        CHECK(good.value().zoneId == 0);
        CHECK(good.value().shnDataRoot == "../9Data/Hero");
    }

    auto defaultsPath = WriteConfig("", "shine-tw2012-zone-defaults.toml");
    auto defaults = LoadConfig(defaultsPath);
    CHECK(defaults.ok());
    if (defaults.ok()) {
        CHECK(defaults.value().playerBindAddress == "127.0.0.1");
        CHECK(defaults.value().playerPort == 9120);
        CHECK(defaults.value().worldManagerHost == "127.0.0.1");
        CHECK(defaults.value().worldManagerPort == 9115);
        CHECK(defaults.value().characterHost == "127.0.0.1");
        CHECK(defaults.value().characterPort == 9100);
        CHECK(defaults.value().worldId == 0);
        CHECK(defaults.value().zoneId == 0);
        CHECK(defaults.value().shnDataRoot == "../9Data/Hero");
    }

    auto badPort = WriteConfig(
        "player_port = 70000\n",
        "shine-tw2012-zone-bad-port.toml");
    CHECK(!LoadConfig(badPort).ok());

    auto badCharacterPort = WriteConfig(
        "character_port = 70000\n",
        "shine-tw2012-zone-bad-character-port.toml");
    CHECK(!LoadConfig(badCharacterPort).ok());

    auto badWorld = WriteConfig(
        "world_id = 256\n",
        "shine-tw2012-zone-bad-world.toml");
    CHECK(!LoadConfig(badWorld).ok());

    auto unknown = WriteConfig(
        "security_bypass = 1\n",
        "shine-tw2012-zone-unknown.toml");
    CHECK(!LoadConfig(unknown).ok());

    std::filesystem::remove(goodPath);
    std::filesystem::remove(defaultsPath);
    std::filesystem::remove(badPort);
    std::filesystem::remove(badCharacterPort);
    std::filesystem::remove(badWorld);
    std::filesystem::remove(unknown);
    return FinishTests("TW2012ZoneConfigTests");
}
