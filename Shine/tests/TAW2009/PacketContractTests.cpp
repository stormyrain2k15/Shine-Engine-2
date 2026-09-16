#include "TestSupport.h"
#include "Protocol/Ara2016/LoginPackets.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TAW2009/AvatarPackets.h"
#include "Protocol/TAW2009/LoginPackets.h"
#include "Protocol/TAW2009/ZonePackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/ZonePackets.h"
#include "TW2012/Login/Session.h"
#include "TW2012/WorldManager/ClientProfileBridge.h"
#include "TW2012/WorldManager/Config.h"
#include "TW2012/FakeAccountRepository.h"
#include "TW2012/FakeConnection.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace ARA = Shine::Protocol::Ara2016;
namespace TW = Shine::Protocol::TW2012;
namespace Login = Shine::TW2012::Login;
namespace TWTests = Shine::TW2012::Tests;

Shine::Protocol::Frame DecodeSent(const Shine::ByteVector& bytes) {
    auto decoded = Shine::Protocol::DecodeFrame(bytes);
    CHECK(decoded.ok());
    return decoded.ok() ? decoded.value() : Shine::Protocol::Frame{};
}

Login::WorldDirectory AraWorlds() {
    return Login::WorldDirectory({TW::WorldEntry{0, "Sweet Alliance", TW::WorldStatus::Empty}});
}

Shine::ByteVector AraVersionPayload(std::string_view stamp, Shine::Byte tail = 0xA5) {
    Shine::ByteVector payload(ARA::kVersionCheckPayloadSize, tail);
    CHECK(stamp.size() + 1 <= payload.size());
    std::copy(stamp.begin(), stamp.end(), payload.begin());
    payload[stamp.size()] = 0;
    return payload;
}

void PutAraField(Shine::ByteVector& payload,
                 std::size_t offset,
                 std::size_t width,
                 std::string_view value) {
    CHECK(value.size() < width);
    const auto count = (std::min)(value.size(), width - 1);
    std::copy_n(value.begin(), count, payload.begin() + static_cast<std::ptrdiff_t>(offset));
}

Shine::ByteVector AraUsLoginPayload(
    std::string_view user,
    std::string_view passwordField,
    std::string_view spawnApps) {
    Shine::ByteVector payload(ARA::kUsLoginPayloadSize, 0);
    PutAraField(payload, ARA::kUsUserNameOffset, ARA::kUsUserNameWidth, user);
    PutAraField(payload, ARA::kUsPasswordFieldOffset, ARA::kUsPasswordFieldWidth, passwordField);
    PutAraField(payload, ARA::kUsSpawnAppsOffset, ARA::kUsSpawnAppsWidth, spawnApps);
    return payload;
}

Shine::ByteVector AraXTrapPayload() {
    return Shine::ByteVector{
        0x1D,
        '3','3','B','5','4','3','B','0','C','A','6','E','7','C','4','1',
        'E','5','D','1','D','0','6','5','1','3','0','7',0x00};
}
}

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

    {
        const auto payload = AraVersionPayload(ARA::kExpectedBuildStamp, 0xCD);
        const auto parsed = ARA::ParseVersionCheckRequest(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) CHECK(parsed.value().buildStamp == ARA::kExpectedBuildStamp);

        auto shortPayload = payload;
        shortPayload.pop_back();
        CHECK(!ARA::ParseVersionCheckRequest(shortPayload).ok());

        auto longPayload = payload;
        longPayload.push_back(0);
        CHECK(!ARA::ParseVersionCheckRequest(longPayload).ok());

        ByteVector unterminated(ARA::kVersionCheckPayloadSize, '1');
        CHECK(!ARA::ParseVersionCheckRequest(unterminated).ok());
    }

    {
        TWTests::FakeConnection connection;
        TWTests::FakeAccountRepository accounts;
        auto worlds = AraWorlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); });
        session.OnConnected();
        const auto sentBefore = connection.sent.size();

        session.OnFrame(Protocol::Frame{
            ARA::kClientVersionCheckWire,
            AraVersionPayload(ARA::kExpectedBuildStamp, 0xF8)});

        CHECK(!connection.closed);
        CHECK(accounts.calls == 0);
        CHECK(!session.authenticated());
        CHECK(connection.sent.size() == sentBefore + 1);
        const auto ack = DecodeSent(connection.sent.back());
        CHECK(ack.opcode == ARA::kClientRightVersionAckWire);
        CHECK(ack.payload == ByteVector({0}));
        CHECK(std::any_of(logs.begin(), logs.end(), [](const std::string& line) {
            return line == "Ara 2016 build accepted version=20160118121313";
        }));

        const auto regional = AraUsLoginPayload(
            "aqua2",
            "098f6bcd4621d373cade4e832627b4f6",
            "Original");
        const auto sentBeforeCapture = connection.sent.size();
        session.OnFrame(Protocol::Frame{ARA::kRegionalLoginRequestWire, regional});

        CHECK(!connection.closed);
        CHECK(accounts.calls == 0);
        CHECK(!session.authenticated());
        CHECK(connection.sent.size() == sentBeforeCapture);
        CHECK(std::any_of(logs.begin(), logs.end(), [](const std::string& line) {
            return line == "ARA2016 US LOGIN decoded user=aqua2 spawnapps=Original auth_field=md5";
        }));

        session.OnFrame(Protocol::Frame{ARA::kXTrapRequestWire, AraXTrapPayload()});
        CHECK(!connection.closed);
        CHECK(accounts.calls == 0);
        CHECK(!session.authenticated());
        CHECK(connection.sent.size() == sentBeforeCapture + 1);
        const auto xtrapAck = DecodeSent(connection.sent.back());
        CHECK(xtrapAck.opcode == ARA::kXTrapAckWire);
        CHECK(xtrapAck.payload == ByteVector({0x01}));
        CHECK(std::any_of(logs.begin(), logs.end(), [](const std::string& line) {
            return line == "Ara 2016 XTrap request acknowledged key_bytes=29";
        }));
    }

    {
        TWTests::FakeConnection connection;
        TWTests::FakeAccountRepository accounts;
        auto worlds = AraWorlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); });
        session.OnConnected();
        session.OnFrame(Protocol::Frame{
            ARA::kClientVersionCheckWire,
            AraVersionPayload(ARA::kExpectedBuildStamp)});
        const auto sentBeforeCapture = connection.sent.size();
        session.OnFrame(Protocol::Frame{
            ARA::kRegionalLoginRequestWire,
            AraUsLoginPayload("token-user", "provider-token-field", "Original")});

        CHECK(!connection.closed);
        CHECK(accounts.calls == 0);
        CHECK(connection.sent.size() == sentBeforeCapture);
        CHECK(std::any_of(logs.begin(), logs.end(), [](const std::string& line) {
            return line == "ARA2016 US LOGIN decoded user=token-user spawnapps=Original auth_field=provider";
        }));
    }

    {
        TWTests::FakeConnection connection;
        TWTests::FakeAccountRepository accounts;
        auto worlds = AraWorlds();
        Login::Session session(connection, accounts, worlds, 291);
        session.OnConnected();
        session.OnFrame(Protocol::Frame{
            ARA::kClientVersionCheckWire,
            AraVersionPayload(ARA::kExpectedBuildStamp)});
        auto malformed = AraXTrapPayload();
        malformed[0] = 0x1C;
        const auto sentBefore = connection.sent.size();
        session.OnFrame(Protocol::Frame{ARA::kXTrapRequestWire, malformed});
        CHECK(connection.closed);
        CHECK(accounts.calls == 0);
        CHECK(connection.sent.size() == sentBefore);
    }

    {
        TWTests::FakeConnection connection;
        TWTests::FakeAccountRepository accounts;
        auto worlds = AraWorlds();
        Login::Session session(connection, accounts, worlds, 291);
        session.OnConnected();
        session.OnFrame(Protocol::Frame{ARA::kClientVersionCheckWire, ByteVector(63, 0)});
        CHECK(connection.closed);
        CHECK(accounts.calls == 0);
    }

    {
        TWTests::FakeConnection connection;
        TWTests::FakeAccountRepository accounts;
        auto worlds = AraWorlds();
        Login::Session session(connection, accounts, worlds, 291);
        session.OnConnected();
        session.OnFrame(Protocol::Frame{
            ARA::kClientVersionCheckWire,
            AraVersionPayload("20160118121314", 0x7E)});
        CHECK(connection.closed);
        CHECK(accounts.calls == 0);
    }

    {
        TWTests::FakeConnection connection;
        TWTests::FakeAccountRepository accounts;
        auto worlds = AraWorlds();
        Login::Session session(connection, accounts, worlds, 291);
        session.OnConnected();
        session.OnFrame(Protocol::Frame{TW::kVersionRequest.wire, {0x12, 0x34}});
        CHECK(!connection.closed);
        const auto ack = DecodeSent(connection.sent.back());
        CHECK(ack.opcode == TW::kVersionAllowedAck.wire);
        CHECK(ack.payload == ByteVector({1, 0}));
    }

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
