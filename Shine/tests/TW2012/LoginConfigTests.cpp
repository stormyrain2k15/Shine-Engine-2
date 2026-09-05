#include "TestSupport.h"
#include "TW2012/Login/Config.h"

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
    using Shine::TW2012::Login::LoadConfig;

    auto goodPath = WriteConfig(
        "bind_address = \"127.0.0.1\"\n"
        "port = 9010\n"
        "log_level = \"debug\"\n"
        "login_procedure = \"dbo.usp_User_loginGame_US\"\n"
        "[[world]]\n"
        "id = 0\n"
        "name = \"Sweet Alliance\"\n"
        "status = 2\n", "shine-tw2012-good.toml");
    auto good = LoadConfig(goodPath);
    CHECK(good.ok());
    if (good.ok()) {
        CHECK(good.value().bindAddress == "127.0.0.1");
        CHECK(good.value().port == 9010);
        CHECK(good.value().logLevel == "debug");
        CHECK(good.value().loginProcedure == "dbo.usp_User_loginGame_US");
        CHECK(good.value().worlds.size() == 1);
        CHECK(good.value().worlds[0].id == 0);
        CHECK(good.value().worlds[0].name == "Sweet Alliance");
        CHECK(good.value().worlds[0].status == 2);
    }

    auto defaultPath = WriteConfig(
        "bind_address = \"127.0.0.1\"\n"
        "port = 9010\n"
        "[[world]]\n"
        "id = 0\n"
        "name = \"Sweet Alliance\"\n"
        "status = 2\n", "shine-tw2012-default.toml");
    auto defaults = LoadConfig(defaultPath);
    CHECK(defaults.ok());
    if (defaults.ok()) CHECK(defaults.value().loginProcedure == "dbo.usp_User_loginGame_US");

    auto badPort = WriteConfig(
        "bind_address = \"127.0.0.1\"\nport = 70000\n", "shine-tw2012-bad-port.toml");
    CHECK(!LoadConfig(badPort).ok());

    auto duplicateWorld = WriteConfig(
        "bind_address = \"127.0.0.1\"\nport = 9010\n"
        "[[world]]\nid = 0\nname = \"One\"\nstatus = 2\n"
        "[[world]]\nid = 0\nname = \"Two\"\nstatus = 2\n", "shine-tw2012-dup.toml");
    CHECK(!LoadConfig(duplicateWorld).ok());

    std::filesystem::remove(goodPath);
    std::filesystem::remove(defaultPath);
    std::filesystem::remove(badPort);
    std::filesystem::remove(duplicateWorld);
    return FinishTests("TW2012LoginConfigTests");
}
