#include "accountframework.h"
#include "twloginidentity.h"

#include "Protocol/TW2012/LoginPackets.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

using namespace Shine::Protocol::TW2012;

#define CHECK(expr)                                                                            \
    do {                                                                                       \
        if (!(expr)) {                                                                         \
            std::cerr << "CHECK failed: " #expr " at " << __FILE__ << ':' << __LINE__ << '\n'; \
            std::exit(1);                                                                      \
        }                                                                                      \
    } while (false)

void TestRetailBatchMapsToObservedTwLoginFields() {
    LaunchOptions options;
    options.loginHost = "127.0.0.1";
    options.loginPort = kTw2012LoginPort;
    options.username = "testtest";

    const auto identity = BuildTwLoginIdentity(options);
    CHECK(identity.ok());
    CHECK(identity.value().username == "127.0.0.1");
    CHECK(identity.value().serial == "-u");
    CHECK(identity.value().uid == "testtest");
    CHECK(identity.value().sid.empty());
}

void TestCompatibilityFieldsRespectTwWireWidths() {
    LaunchOptions hostTooLong;
    hostTooLong.loginHost = std::string(kUsernameWidth + 1, 'h');
    hostTooLong.username = "testtest";
    CHECK(!BuildTwLoginIdentity(hostTooLong).ok());

    LaunchOptions userTooLong;
    userTooLong.loginHost = "127.0.0.1";
    userTooLong.username = std::string(kUidWidth + 1, 'u');
    CHECK(!BuildTwLoginIdentity(userTooLong).ok());
}

void TestTwIdentityDoesNotInventSidOrCredentials() {
    LaunchOptions options;
    options.loginHost = "10.20.30.40";
    options.username = "observer";

    const auto identity = BuildTwLoginIdentity(options);
    CHECK(identity.ok());
    CHECK(identity.value().username == "10.20.30.40");
    CHECK(identity.value().serial == "-u");
    CHECK(identity.value().uid == "observer");
    CHECK(identity.value().sid.empty());
}

void TestAccountFrameworkAcceptsTwIdentityObject() {
    AccountFrameWork account([](Shine::ByteView) {});
    TwLoginIdentity identity;
    identity.username = "127.0.0.1";
    identity.serial = "-u";
    identity.uid = "testtest";

    CHECK(!account.TryUserLogin(identity));
    CHECK(account.state() == AccountState::Failed);
}

} // namespace

int main() {
    TestRetailBatchMapsToObservedTwLoginFields();
    TestCompatibilityFieldsRespectTwWireWidths();
    TestTwIdentityDoesNotInventSidOrCredentials();
    TestAccountFrameworkAcceptsTwIdentityObject();
    std::cout << "TW_LOGIN_IDENTITY_TESTS=PASS\n";
    return 0;
}
