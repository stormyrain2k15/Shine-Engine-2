#include "TestSupport.h"
#include "TW2012/Login/Session.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "FakeAccountRepository.h"
#include "FakeConnection.h"
#include "FakeWorldTransferBroker.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {
using namespace Shine;
using namespace Shine::Protocol;
using namespace Shine::Protocol::TW2012;
using namespace Shine::TW2012;
using namespace Shine::TW2012::Tests;

Frame DecodeSent(const ByteVector& bytes) {
    auto decoded = DecodeFrame(bytes);
    CHECK(decoded.ok());
    return decoded.ok() ? decoded.value() : Frame{};
}

ByteVector FixedLoginPayload(const TwLoginIdentity& identity) {
    ByteVector payload(kLoginPayloadSize, 0);
    auto put = [&](std::size_t offset, std::size_t width, const std::string& value) {
        CHECK(value.size() <= width);
        std::copy(value.begin(), value.end(), payload.begin() + static_cast<std::ptrdiff_t>(offset));
    };
    put(0, kUsernameWidth, identity.username);
    put(kUsernameWidth, kSerialWidth, identity.serial);
    put(kUsernameWidth + kSerialWidth, kUidWidth, identity.uid);
    put(kUsernameWidth + kSerialWidth + kUidWidth, kSidWidth, identity.sid);
    return payload;
}

ByteVector BrightKingdomLoginPayload(const std::string& username, const std::string& password) {
    constexpr std::size_t kFieldWidth = 16;
    ByteVector payload(kFieldWidth * 2, 0);
    CHECK(username.size() <= kFieldWidth);
    CHECK(password.size() <= kFieldWidth);
    std::copy(username.begin(), username.end(), payload.begin());
    std::copy(password.begin(), password.end(), payload.begin() + kFieldWidth);
    return payload;
}

ByteVector Shine2005LoginPayload(const std::string& username, const std::string& password) {
    constexpr std::size_t kFieldWidth = 16;
    ByteVector payload(kFieldWidth * 2, 0);
    CHECK(username.size() <= kFieldWidth);
    CHECK(password.size() <= kFieldWidth);
    std::copy(username.begin(), username.end(), payload.begin());
    std::copy(password.begin(), password.end(), payload.begin() + kFieldWidth);
    return payload;
}

Login::WorldDirectory Worlds() {
    return Login::WorldDirectory({WorldEntry{0, "Sweet Alliance", WorldStatus::Empty}});
}

ByteVector OracleTransferGuid() {
    return ByteVector{
        0x8F,0x08,0x81,0x7B,0x59,0x63,0x7C,0x7A,0x02,0x57,0xD0,0x71,0xB3,0x0D,0xD1,0x3C,
        0x17,0x10,0x95,0x79,0x98,0x43,0xCC,0x00,0x6B,0x2B,0x0A,0x29,0x23,0x0B,0xA8,0x19,
        0x9B,0x3E,0x69,0x51,0x7C,0x7A,0x80,0x67,0xAA,0x01,0xB9,0x01,0x59,0x7F,0xC0,0x10,
        0xA3,0x72,0xE7,0x2B,0xC5,0x3F,0xDA,0x6F,0x7F,0x5C,0x18,0x20,0x21,0x78,0x3F,0x57};
}
}

int main() {
    using namespace Shine;
    using namespace Shine::Protocol::TW2012;
    using namespace Shine::TW2012;
    using namespace Shine::TW2012::Tests;

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        auto worlds = Worlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); });

        session.OnConnected();

        CHECK(connection.sent.size() == 1);
        const auto seed = DecodeSent(connection.sent[0]);
        CHECK(seed.opcode == kSeedAck.wire);
        CHECK(seed.payload == ByteVector({0x23, 0x01}));
        CHECK(!connection.closed);
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        accounts.next = Login::AuthResult{Login::AuthStatus::Accepted, 6};
        auto worlds = Worlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); });
        session.OnConnected();

        std::string launcherUser = "127.0.0.1";
        launcherUser.push_back(static_cast<char>(0x8A));
        std::string launcherSerial = "-u";
        launcherSerial.push_back(static_cast<char>(0x9F));
        session.OnFrame(Frame{kTwLoginRequest.wire,
            FixedLoginPayload(TwLoginIdentity{launcherUser, launcherSerial, "testtest", ""})});

        CHECK(!connection.closed);
        CHECK(accounts.calls == 1);
        CHECK(accounts.last.username == "test");
        CHECK(accounts.last.serial == "test");
        CHECK(accounts.last.uid == "testtest");
        CHECK(accounts.last.sid.empty());
        CHECK(session.authenticated());
        CHECK(session.accountId() == 6);

        const auto loginAck = DecodeSent(connection.sent.back());
        CHECK(loginAck.opcode == kLoginAck.wire);
        ByteVector expected{1, 0};
        const std::string name = "Sweet Alliance";
        expected.insert(expected.end(), name.begin(), name.end());
        expected.insert(expected.end(), kWorldNameWidth - name.size(), 0);
        expected.push_back(static_cast<Byte>(WorldStatus::Offline));
        CHECK(loginAck.payload == expected);
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        accounts.next = Login::AuthResult{Login::AuthStatus::Accepted, 3};
        auto worlds = Worlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); });
        session.OnConnected();

        session.OnFrame(Frame{0x0C06, BrightKingdomLoginPayload("test", "bright-secret")});

        CHECK(!connection.closed);
        CHECK(accounts.calls == 1);
        CHECK(accounts.last.username == "test");
        CHECK(accounts.last.serial == "test");
        CHECK(session.authenticated());
        CHECK(session.accountId() == 3);
        const auto loginAck = DecodeSent(connection.sent.back());
        CHECK(loginAck.opcode == kLoginAck.wire);

        std::string joined;
        for (const auto& line : logs) joined += line + '\n';
        CHECK(joined.find("Shine V2 2006 login request user=test") != std::string::npos);
        CHECK(joined.find("bright-secret") == std::string::npos);
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        accounts.next = Login::AuthResult{Login::AuthStatus::Accepted, 3};
        auto worlds = Worlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); });
        session.OnConnected();

        session.OnFrame(Frame{0x0C04, Shine2005LoginPayload("test", "shine-secret")});

        CHECK(!connection.closed);
        CHECK(accounts.calls == 1);
        CHECK(session.authenticated());
        CHECK(session.accountId() == 3);
        const auto loginAck = DecodeSent(connection.sent.back());
        CHECK(loginAck.opcode == 0x0C08);
        ByteVector expected{1, 0};
        const std::string name = "Sweet Alliance";
        expected.insert(expected.end(), name.begin(), name.end());
        expected.insert(expected.end(), kWorldNameWidth - name.size(), 0);
        expected.push_back(static_cast<Byte>(WorldStatus::Offline));
        CHECK(loginAck.payload == expected);

        std::string joined;
        for (const auto& line : logs) joined += line + '\n';
        CHECK(joined.find("Shine 2005 login request user=test") != std::string::npos);
        CHECK(joined.find("shine-secret") == std::string::npos);
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        accounts.next = Login::AuthResult{Login::AuthStatus::Accepted, 6};
        FakeWorldTransferBroker transfers;
        transfers.endpoint = Login::WorldEndpoint{
            0, WorldStatus::Low, "127.0.0.1", 9110};
        auto worlds = Worlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); }, &transfers, 0x1234);
        session.OnConnected();
        session.OnFrame(Frame{0x0C04, Shine2005LoginPayload("test", "shine-secret")});
        CHECK(session.authenticated());

        session.OnFrame(Frame{0x0C09, ByteVector{0}});

        CHECK(!connection.closed);
        CHECK(transfers.findCalls == 1);
        CHECK(transfers.prepareCalls == 1);
        CHECK(transfers.lastWorldId == 0);
        CHECK(transfers.lastAccountId == 6);

        const auto ack = DecodeSent(connection.sent.back());
        CHECK(ack.opcode == 0x0C0A);
        CHECK(ack.payload.size() == 21);
        if (ack.payload.size() == 21) {
            CHECK(ack.payload[0] == static_cast<Byte>(WorldStatus::Low));
            const std::string host = "127.0.0.1";
            CHECK(std::equal(host.begin(), host.end(), ack.payload.begin() + 1));
            CHECK(ack.payload[17] == 0x96);
            CHECK(ack.payload[18] == 0x23);
            CHECK(ack.payload[19] == 0x34);
            CHECK(ack.payload[20] == 0x12);
        }
        CHECK(std::any_of(logs.begin(), logs.end(), [](const std::string& line) {
            return line == "Shine 2005 world selected id=0 transfer=127.0.0.1:9110 handle=4660";
        }));
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        accounts.next = Login::AuthResult{Login::AuthStatus::Accepted, 6};
        FakeWorldTransferBroker transfers;
        transfers.endpoint = Login::WorldEndpoint{
            0, WorldStatus::Low, "127.0.0.1", 9110};
        auto worlds = Worlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); }, &transfers);
        session.OnConnected();
        session.OnFrame(Frame{kTwLoginRequest.wire,
            FixedLoginPayload(TwLoginIdentity{"test", "test", "", ""})});
        CHECK(session.authenticated());

        session.OnFrame(Frame{kWorldSelectRequest.wire, ByteVector{0}});

        const auto oracleGuid = OracleTransferGuid();
        CHECK(!connection.closed);
        CHECK(transfers.findCalls == 1);
        CHECK(transfers.prepareCalls == 1);
        CHECK(transfers.lastWorldId == 0);
        CHECK(transfers.lastAccountId == 6);
        CHECK(transfers.lastGuid == oracleGuid);

        const auto ack = DecodeSent(connection.sent.back());
        CHECK(ack.opcode == kWorldSelectAck.wire);
        CHECK(ack.payload.size() == kWorldSelectAckPayloadSize);
        if (ack.payload.size() == kWorldSelectAckPayloadSize) {
            CHECK(ack.payload[0] == static_cast<Byte>(WorldStatus::Low));
            CHECK(ack.payload[17] == 0x96);
            CHECK(ack.payload[18] == 0x23);
            CHECK(std::equal(oracleGuid.begin(), oracleGuid.end(), ack.payload.begin() + 19));
        }
        CHECK(std::any_of(logs.begin(), logs.end(), [](const std::string& line) {
            return line == "world selected id=0 transfer=127.0.0.1:9110";
        }));
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        auto worlds = Worlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); });
        session.OnConnected();

        session.OnTransportBytesReceived(7);
        CHECK(std::any_of(logs.begin(), logs.end(), [](const std::string& line) {
            return line == "transport rx bytes=7";
        }));

        session.OnFrame(Frame{kXTrapRequest.wire, {0xDE, 0xAD}});
        CHECK(DecodeSent(connection.sent.back()).opcode == kXTrapAck.wire);
        CHECK(DecodeSent(connection.sent.back()).payload == ByteVector({1, 0}));

        CHECK(kVersionAllowedAck.normalized == 0x0303);
        CHECK(kVersionAllowedAck.wire == 0x0C03);
        session.OnFrame(Frame{kVersionRequest.wire, {0x12, 0x34}});
        CHECK(DecodeSent(connection.sent.back()).opcode == kVersionAllowedAck.wire);
        CHECK(DecodeSent(connection.sent.back()).payload == ByteVector({1, 0}));
        CHECK(std::any_of(logs.begin(), logs.end(), [](const std::string& line) {
            return line == "version ACK tx=04-03-0C-01-00";
        }));

        CHECK(worlds.SetStatus(0, WorldStatus::Low));
        session.OnFrame(Frame{kWorldStatusRequest.wire, {}});
        const auto status = DecodeSent(connection.sent.back());
        CHECK(status.opcode == kWorldStatusAck.wire);
        CHECK(!status.payload.empty());
        if (!status.payload.empty()) CHECK(status.payload.back() == static_cast<Byte>(WorldStatus::Low));
        CHECK(!connection.closed);
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        auto worlds = Worlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); });
        session.OnConnected();
        const auto before = connection.sent.size();
        session.OnFrame(Frame{0x7FFF, {1, 2}});
        CHECK(!connection.closed);
        CHECK(connection.sent.size() == before);
        CHECK(!logs.empty());
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        auto worlds = Worlds();
        Login::Session session(connection, accounts, worlds, 291);
        session.OnConnected();
        session.OnFrame(Frame{kTwLoginRequest.wire, ByteVector(99, 0)});
        CHECK(connection.closed);
        CHECK(accounts.calls == 0);
    }

    {
        struct FailureCase { Login::AuthStatus status; LoginError error; };
        const FailureCase cases[] = {
            {Login::AuthStatus::Rejected, LoginError::InvalidIDOrPassword},
            {Login::AuthStatus::Blocked, LoginError::Blocked},
            {Login::AuthStatus::LoginDisabled, LoginError::WorldServersDownForMaintenance},
            {Login::AuthStatus::BackendUnavailable, LoginError::DatabaseError},
        };
        for (const auto& item : cases) {
            FakeConnection connection;
            FakeAccountRepository accounts;
            accounts.next = Login::AuthResult{item.status, 0};
            auto worlds = Worlds();
            Login::Session session(connection, accounts, worlds, 291);
            session.OnConnected();
            session.OnFrame(Frame{kTwLoginRequest.wire,
                FixedLoginPayload(TwLoginIdentity{"test", "test", "", ""})});
            const auto failure = DecodeSent(connection.sent.back());
            CHECK(failure.opcode == kLoginFailAck.wire);
            CHECK(failure.payload == EncodeLoginError(item.error));
            CHECK(!session.authenticated());
        }
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        accounts.next = Login::AuthResult{Login::AuthStatus::Accepted, 6};
        auto worlds = Worlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); });
        session.OnConnected();
        session.OnFrame(Frame{kTwLoginRequest.wire,
            FixedLoginPayload(TwLoginIdentity{"visible-user", "secret-password", "secret-uid", "secsid"})});
        std::string joined;
        for (const auto& line : logs) joined += line + '\n';
        CHECK(joined.find("visible-user") != std::string::npos);
        CHECK(joined.find("secret-password") == std::string::npos);
        CHECK(joined.find("secret-uid") == std::string::npos);
        CHECK(joined.find("secsid") == std::string::npos);
    }

    return FinishTests("TW2012LoginSessionTests");
}
