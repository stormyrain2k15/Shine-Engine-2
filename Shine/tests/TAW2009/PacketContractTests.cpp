#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TAW2009/AvatarPackets.h"
#include "Protocol/TAW2009/LoginPackets.h"
#include "Protocol/TAW2009/ZonePackets.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/ZonePackets.h"
#include "TW2012/FakeAccountRepository.h"
#include "TW2012/FakeConnection.h"
#include "TW2012/FakeWorldTransferBroker.h"
#include "TW2012/Login/Session.h"
#include "TW2012/Login/WorldDirectory.h"
#include "TW2012/WorldManager/ClientProfileBridge.h"
#include "TW2012/WorldManager/Config.h"
#include "TW2012/WorldManager/TransferRegistry.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

Shine::Protocol::Frame DecodeSent(const Shine::ByteVector& bytes) {
    auto decoded = Shine::Protocol::DecodeFrame(bytes);
    CHECK(decoded.ok());
    return decoded.ok() ? decoded.value() : Shine::Protocol::Frame{};
}

Shine::ByteVector TAWLoginPayload(const std::string& username, const std::string& password) {
    namespace TAW = Shine::Protocol::TAW2009;
    Shine::ByteVector payload(TAW::kLoginPayloadSize, 0);
    CHECK(username.size() <= TAW::kLoginUserIdWidth);
    CHECK(password.size() <= TAW::kLoginPasswordWidth);
    std::copy(username.begin(), username.end(), payload.begin());
    std::copy(password.begin(), password.end(),
              payload.begin() + static_cast<std::ptrdiff_t>(TAW::kLoginUserIdWidth));
    return payload;
}

}

int main() {
    using namespace Shine;
    namespace TAW = Shine::Protocol::TAW2009;
    namespace TW = Shine::Protocol::TW2012;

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
    CHECK(TAW::kLoginWorldPayloadSize == 18);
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
    std::copy(password.begin(), password.end(),
              login.begin() + static_cast<std::ptrdiff_t>(TAW::kLoginUserIdWidth));

    auto parsedLogin = TAW::ParseLoginRequest(login);
    CHECK(parsedLogin.ok());
    if (parsedLogin.ok()) {
        CHECK(parsedLogin.value().username == user);
        CHECK(parsedLogin.value().password == password);
    }
    CHECK(!TAW::ParseLoginRequest(ByteVector(TAW::kLoginPayloadSize - 1, 0)).ok());
    CHECK(!TAW::ParseLoginRequest(ByteVector(TAW::kLoginPayloadSize + 1, 0)).ok());

    ByteVector loginWorld(TAW::kLoginWorldPayloadSize, 0);
    std::copy(user.begin(), user.begin() + 12, loginWorld.begin());
    loginWorld[16] = 0x34;
    loginWorld[17] = 0x12;
    auto parsedLoginWorld = TAW::ParseLoginWorldRequest(loginWorld);
    CHECK(parsedLoginWorld.ok());
    if (parsedLoginWorld.ok()) {
        CHECK(parsedLoginWorld.value().userId[0] == 't');
        CHECK(parsedLoginWorld.value().userId[11] == 't');
        CHECK(parsedLoginWorld.value().clientHandle == 0x1234);
    }
    CHECK(!TAW::ParseLoginWorldRequest(ByteVector(17, 0)).ok());
    CHECK(!TAW::ParseLoginWorldRequest(ByteVector(19, 0)).ok());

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
    CHECK(!TAW::EncodeWorldSelectAck(0x06, "12345678901234567", 9110, 1).ok());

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
        CHECK(roster.value()[0] == 0x78);
        CHECK(roster.value()[1] == 0x56);
        CHECK(roster.value()[2] == 1);

        const ByteView source(internal.data() + 3, TAW::kTW2012AvatarRecordSize);
        const ByteView converted(roster.value().data() + 3, TAW::kAvatarRecordSize);
        CHECK(std::equal(converted.begin(), converted.begin() + 0x59, source.begin()));
        CHECK(std::equal(converted.begin() + 0x59, converted.end(), source.begin() + 0x5B));
        CHECK(converted[0x58] == source[0x58]);
        CHECK(converted[0x59] == source[0x5B]);
        CHECK(converted[0x74] == source[0x76]);
    }

    ByteVector malformed = internal;
    malformed.pop_back();
    CHECK(!TAW::ConvertAvatarListFromTW2012(malformed).ok());

    ByteVector five(3 + 5 * TAW::kTW2012AvatarRecordSize, 0);
    five[2] = 5;
    CHECK(!TAW::ConvertAvatarListFromTW2012(five).ok());

    ByteVector failure{0x34, 0x12, 0xFF};
    auto convertedFailure = TAW::ConvertAvatarListFromTW2012(failure);
    CHECK(convertedFailure.ok());
    if (convertedFailure.ok()) CHECK(convertedFailure.value() == failure);

    {
        using namespace Shine::TW2012;
        using namespace Shine::TW2012::Tests;

        FakeConnection connection;
        FakeAccountRepository accounts;
        accounts.next = Login::AuthResult{Login::AuthStatus::Accepted, 6};
        FakeWorldTransferBroker transfers;
        transfers.endpoint = Login::WorldEndpoint{
            0, TW::WorldStatus::Low, "127.0.0.1", 9110};
        Login::WorldDirectory worlds({TW::WorldEntry{
            0, "Sweet Alliance", TW::WorldStatus::Empty}});
        std::vector<std::string> logs;

        Login::Session session(
            connection,
            accounts,
            worlds,
            291,
            [&](const std::string& line) { logs.push_back(line); },
            &transfers,
            0x1234);
        session.OnConnected();
        session.OnFrame(Protocol::Frame{
            TAW::kLoginRequestWire,
            TAWLoginPayload("test", "taw-secret")});

        CHECK(!connection.closed);
        CHECK(session.authenticated());
        CHECK(accounts.calls == 1);
        CHECK(DecodeSent(connection.sent.back()).opcode == TAW::kLoginAckWire);
        CHECK(std::any_of(logs.begin(), logs.end(), [](const std::string& line) {
            return line == "TAW 2009 login request user=test";
        }));
        std::string joined;
        for (const auto& line : logs) joined += line + '\n';
        CHECK(joined.find("taw-secret") == std::string::npos);

        session.OnFrame(Protocol::Frame{TAW::kWorldSelectRequestWire, ByteVector{0}});
        CHECK(!connection.closed);
        CHECK(transfers.prepareCalls == 1);
        CHECK(transfers.lastClientHandle == 0x1234);
        const auto ack = DecodeSent(connection.sent.back());
        CHECK(ack.opcode == TAW::kWorldSelectAckWire);
        CHECK(ack.payload.size() == TAW::kWorldSelectAckPayloadSize);
        if (ack.payload.size() == TAW::kWorldSelectAckPayloadSize) {
            CHECK(ack.payload[19] == 0x34);
            CHECK(ack.payload[20] == 0x12);
        }
    }

    {
        namespace WM = Shine::TW2012::WorldManager;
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

        WM::TransferRegistry transfers;
        const TW::WillLoginRequest transfer{
            .clientHandle = 0x1234,
            .worldId = 0,
            .userNo = 6,
            .userId = TW::PackLoginUserId("test"),
            .validation = {},
        };
        CHECK(transfers.Add(transfer));

        ByteVector payload(TAW::kLoginWorldPayloadSize, 0);
        const std::string transferUser = "test";
        std::copy(transferUser.begin(), transferUser.end(), payload.begin());
        payload[16] = 0x34;
        payload[17] = 0x12;
        auto request = TAW::ParseLoginWorldRequest(payload);
        CHECK(request.ok());
        if (request.ok()) {
            auto wrong = request.value();
            wrong.clientHandle = 0x1235;
            CHECK(!transfers.Consume(wrong).has_value());
            CHECK(transfers.size() == 1);
            CHECK(transfers.Consume(request.value()).value_or(0) == 6);
            CHECK(transfers.size() == 0);
        }
    }

    return FinishTests("TAW2009PacketContractTests");
}
