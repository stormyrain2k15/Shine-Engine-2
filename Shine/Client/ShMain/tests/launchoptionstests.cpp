#include "launchoptions.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

#define CHECK(expr)                                                                            \
    do {                                                                                       \
        if (!(expr)) {                                                                         \
            std::cerr << "CHECK failed: " #expr " at " << __FILE__ << ':' << __LINE__ << '\n'; \
            std::exit(1);                                                                      \
        }                                                                                      \
    } while (false)

void TestRetailBatchSyntax() {
    const std::vector<std::string> args{
        "Fiesta.exe",
        "-i",
        "127.0.0.1",
        "-u",
        "testtest",
    };

    auto parsed = ParseLaunchOptions(args);
    CHECK(parsed.ok());
    CHECK(parsed.value().loginHost == "127.0.0.1");
    CHECK(parsed.value().loginPort == 9010);
    CHECK(parsed.value().username == "testtest");
}

void TestOrderIsNotSignificant() {
    const std::vector<std::string> args{
        "Fiesta.exe",
        "-u",
        "testtest",
        "-i",
        "127.0.0.1",
    };

    auto parsed = ParseLaunchOptions(args);
    CHECK(parsed.ok());
    CHECK(parsed.value().loginHost == "127.0.0.1");
    CHECK(parsed.value().loginPort == 9010);
    CHECK(parsed.value().username == "testtest");
}

void TestMissingRequiredValueFails() {
    auto noIp = ParseLaunchOptions({"Fiesta.exe", "-u", "testtest"});
    CHECK(!noIp.ok());

    auto noUser = ParseLaunchOptions({"Fiesta.exe", "-i", "127.0.0.1"});
    CHECK(!noUser.ok());

    auto danglingIp = ParseLaunchOptions({"Fiesta.exe", "-i"});
    CHECK(!danglingIp.ok());
}

void TestUnknownSwitchFails() {
    auto parsed = ParseLaunchOptions({
        "Fiesta.exe",
        "-i",
        "127.0.0.1",
        "-u",
        "testtest",
        "-x",
        "junk",
    });
    CHECK(!parsed.ok());
}

} // namespace

int main() {
    TestRetailBatchSyntax();
    TestOrderIsNotSignificant();
    TestMissingRequiredValueFails();
    TestUnknownSwitchFails();
    std::cout << "LAUNCH_OPTIONS_TESTS=PASS\n";
    return 0;
}
