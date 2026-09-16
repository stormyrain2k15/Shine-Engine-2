#include "TestSupport.h"
#include "Protocol/Ara2016/LoginPackets.h"
#include "Protocol/TAW2009/AvatarPackets.h"
#include "Protocol/TAW2009/LoginPackets.h"
#include "Protocol/TAW2009/ZonePackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/ZonePackets.h"
#include "TW2012/WorldManager/ClientProfileBridge.h"
#include "TW2012/WorldManager/Config.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>

int main() {
    using namespace Shine;
    namespace ARA = Shine::Protocol::Ara2016;
    namespace TAW = Shine::Protocol::TAW2009;
    namespace TW = Shine::Protocol::TW2012;
    namespace WM = Shine::TW2012::WorldManager;

    static_assert(ARA::kClientVersionCheckWire == 0x0C65);
    static_assert(ARA::kClientWrongVersionAckWire == 0x0C66);
    static_assert(ARA::kClientRightVersionAckWire == 0x0C67);
    static_assert(ARA::kRegionalLoginRequestWire == 0x0C68);
    static_assert(ARA::kVersionCheckPayloadSize == 64);
    static_assert(ARA::kRegionalLoginPayloadSize == 316);

    static_assert(TAW::kLoginRequestWire == 0x0C06);
    static_assert(TAW::kLoginFailAckWire == 0x0C09);
    static_assert(TAW::kLoginAckWire == 0x0C0A);
    static_assert(TAW::kWorldSelectRequestWire == 0x0C0B);
    static_assert(TAW::kWorldSelectAckWire == 0x0C0C);
    static_assert(TAW::kLoginWorldRequestWire == 0x0C0F);
    static_assert(TAW::kLoginWorldAckWire == 0x0C14);
    static_assert(TW::kCharacterLoginRequest.wire == 0x1001);
    static_assert(TW::kCharacterLoginAck.wire == 0x1003);
    static_assert(TAW::kMapLoginRequestWire == 0x1801);
    static_assert(TAW::kMapLoginAckWire == 0x1802);
    static_assert(TAW::kMapLoginCompleteWire == 0x1803);

    CHECK(TAW::kLoginUserIdWidth == 18);
    CHECK(TAW::kLoginPasswordWidth == 16);
    CHECK(TAW::kLoginPayloadSize == 34);
    CHECK(TAW::kLoginWorldUserIdWidth == 18);
    CHECK(TAW::kLoginWorldPayloadSize == 20);
    CHECK(TAW::kWorldSelectAckPayloadSize == 21);
    CHECK(TAW::kAvatarRecordSize == 0x75);
    CHECK(TAW::kMaximumAvatarCount == 4);
    CHECK(TAW::kMapLoginRequestPayloadSize == 18);
    CHECK(TAW::kMapLoginAckPayloadSize == 238);
    CHECK(TAW::kMapLoginCompletePayloadSize == 32);
    CHECK(TW::kMapLoginChecksumOffset == TAW::kMapLoginRequestPayloadSize);
    CHECK(TW::kMapLoginAckPayloadSize == TAW::kMapLoginAckPayloadSize);

    ByteVector login(TAW::kLoginPayloadSize, 0);
    const std::string user = "test-account";
    const std::string password = "secret";
    std::copy(user.begin(), user.end(), login.begin());
    std::copy(
        password.begin(),
        password.end(),
        login.begin() + static_cast<std::ptrdiff_t>(TAW::kLoginUserIdWidth));

    auto parsedLogin = TAW::ParseLoginRequest(login);
    CHECK(parsedLogin.ok());
    if (parsedLogin.ok()) {
        CHECK(parsedLogin.value().username == user);
        CHECK(parsedLogin.value().password == password);
    }
    CHECK(!TAW::ParseLoginRequest(ByteVector(33, 0)).ok());
    CHECK(!TAW::ParseLoginRequest(ByteVector(35, 0)).ok());

    ByteVector loginWorld(TAW::kLoginWorldPayloadSize, 0);
    const std::string transferUser = "test";
    std::copy(transferUser.begin(), transferUser.end(), loginWorld.begin());
    loginWorld[18] = 0x34;
    loginWorld[19] = 0x12;
    auto parsedLoginWorld = TAW::ParseLoginWorldRequest(loginWorld);
    CHECK(parsedLoginWorld.ok());
    if (parsedLoginWorld.ok()) {
        CHECK(parsedLoginWorld.value().userId[0] == 't');
        CHECK(parsedLoginWorld.value().userId[3] == 't');
        CHECK(parsedLoginWorld.value().userId[17] == 0);
        CHECK(parsedLoginWorld.value().validation == 0x1234);
    }
    CHECK(!TAW::ParseLoginWorldRequest(ByteVector(19, 0)).ok());
    CHECK(!TAW::ParseLoginWorldRequest(ByteVector(21, 0)).ok());

    auto worldAck = TAW::EncodeWorldSelectAck(0x06, "127.0.0.1", 9110, 0x1234);
    CHECK(worldAck.ok());
    if (worldAck.ok()) {
        CHECK(worldAck.value().size() == 21);
        CHECK(worldAck.value()[0] == 0x06);
        CHECK(worldAck.value()[17] == 0x96);
        CHECK(worldAck.value()[18] == 0x23);
        CHECK(worldAck.value()[19] == 0x34);
        CHECK(worldAck.value()[20] == 0x12);
    }

    ByteVector internal(3 + TAW::kTW2012AvatarRecordSize, 0);
    internal[0] = 0x78;
    internal[1] = 0x56;
    internal[2] = 1;
    for (std::size_t i = 0; i < TAW::kTW2012AvatarRecordSize; ++i) {
        internal[3 + i] = static_cast<Byte>(i);
    }

    auto roster = TAW::ConvertAvatarListFromTW2012(internal);
    CHECK(roster.ok());
    if (roster.ok()) {
        CHECK(roster.value().size() == 3 + TAW::kAvatarRecordSize);
        const ByteView source(internal.data() + 3, TAW::kTW2012AvatarRecordSize);
        const ByteView converted(roster.value().data() + 3, TAW::kAvatarRecordSize);
        CHECK(std::equal(converted.begin(), converted.begin() + 0x59, source.begin()));
        CHECK(std::equal(converted.begin() + 0x59, converted.end(), source.begin() + 0x5B));
    }

    ByteVector five(3 + 5 * TAW::kTW2012AvatarRecordSize, 0);
    five[2] = 5;
    CHECK(!TAW::ConvertAvatarListFromTW2012(five).ok());

    const auto path = std::filesystem::temp_directory_path() / "shine-taw2009-wm.toml";
    {
        std::ofstream out(path, std::ios::trunc);
        out << "client_profile = \"taw2009\"\n";
    }
    auto config = WM::LoadConfig(path);
    CHECK(config.ok());
    if (config.ok()) {
        CHECK(config.value().clientProfile == WM::ClientProfile::TAW2009);
        CHECK(std::string(WM::ClientProfileName(config.value().clientProfile)) == "taw2009");
    }
    std::filesystem::remove(path);

    CHECK(WM::LoginWorldRequestOpcode(WM::ClientProfile::TAW2009) == TAW::kLoginWorldRequestWire);
    CHECK(WM::LoginWorldAckOpcode(WM::ClientProfile::TAW2009) == TAW::kLoginWorldAckWire);
    auto tawRoster = WM::AdaptRosterForClient(WM::ClientProfile::TAW2009, internal);
    CHECK(tawRoster.ok());
    if (tawRoster.ok()) CHECK(tawRoster.value().size() == 3 + TAW::kAvatarRecordSize);

    return FinishTests("TAW2009PacketContractTests");
}
