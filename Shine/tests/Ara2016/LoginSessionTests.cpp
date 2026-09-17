#include "TestSupport.h"
#include "Protocol/Ara2016/LoginPackets.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "TW2012/Login/Session.h"
#include "TW2012/FakeAccountRepository.h"
#include "TW2012/FakeConnection.h"
#include "TW2012/FakeWorldTransferBroker.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace {
namespace ARA = Shine::Protocol::Ara2016;
namespace TW = Shine::Protocol::TW2012;
namespace Login = Shine::TW2012::Login;
namespace Tests = Shine::TW2012::Tests;

class AraAwareAccountRepository final : public Login::IAccountRepository {
public:
    Login::AuthResult Authenticate(const TW::TwLoginIdentity& identity) override {
        ++legacyCalls;
        lastLegacy = identity;
        return legacyNext;
    }

    Login::AuthResult AuthenticateAra(const TW::TwLoginIdentity& identity) {
        ++araCalls;
        lastAra = identity;
        return araNext;
    }

    int legacyCalls{0};
    int araCalls{0};
    TW::TwLoginIdentity lastLegacy;
    TW::TwLoginIdentity lastAra;
    Login::AuthResult legacyNext{};
    Login::AuthResult araNext{};
};

Shine::Protocol::Frame DecodeSent(const Shine::ByteVector& bytes) {
    auto decoded = Shine::Protocol::DecodeFrame(bytes);
    CHECK(decoded.ok());
    return decoded.ok() ? decoded.value() : Shine::Protocol::Frame{};
}

Login::WorldDirectory Worlds() {
    return Login::WorldDirectory({TW::WorldEntry{0, "Sweet Alliance", TW::WorldStatus::Empty}});
}

Shine::ByteVector VersionPayload() {
    Shine::ByteVector payload(ARA::kVersionCheckPayloadSize, 0);
    std::copy(ARA::kExpectedBuildStamp.begin(), ARA::kExpectedBuildStamp.end(), payload.begin());
    return payload;
}

void PutFixed(Shine::ByteVector& payload,
              std::size_t offset,
              std::size_t width,
              std::string_view value) {
    CHECK(value.size() < width);
    std::copy(value.begin(), value.end(),
              payload.begin() + static_cast<std::ptrdiff_t>(offset));
}

Shine::ByteVector LoginPayload(
    std::string_view user,
    std::string_view authField,
    std::string_view spawnApps = "Original") {
    Shine::ByteVector payload(ARA::kUsLoginPayloadSize, 0);
    PutFixed(payload, ARA::kUsUserNameOffset, ARA::kUsUserNameWidth, user);
    PutFixed(payload, ARA::kUsPasswordFieldOffset, ARA::kUsPasswordFieldWidth, authField);
    PutFixed(payload, ARA::kUsSpawnAppsOffset, ARA::kUsSpawnAppsWidth, spawnApps);
    return payload;
}

void SelectAra(Login::Session& session) {
    session.OnConnected();
    session.OnFrame(Shine::Protocol::Frame{ARA::kClientVersionCheckWire, VersionPayload()});
}
}

int main() {
    using namespace Shine;

    static_assert(TW::kWorldSelectRequest.wire == 0x0C0B);
    static_assert(TW::kWorldSelectAck.wire == 0x0C0C);
    static_assert(TW::kWorldSelectAckPayloadSize == 83);
    static_assert(TW::kWorldTransferGuidWidth == 64);

    {
        Tests::FakeConnection connection;
        AraAwareAccountRepository accounts;
        accounts.legacyNext = Login::AuthResult{Login::AuthStatus::Accepted, 77};
        accounts.araNext = Login::AuthResult{Login::AuthStatus::Accepted, 77};
        auto worlds = Worlds();
        Login::Session session(connection, accounts, worlds, 291);
        SelectAra(session);
        const auto sentBeforeLogin = connection.sent.size();

        session.OnFrame(Protocol::Frame{
            ARA::kRegionalLoginRequestWire,
            LoginPayload("aqua2", "098f6bcd4621d373cade4e832627b4f6")});

        CHECK(!connection.closed);
        CHECK(accounts.legacyCalls == 0);
        CHECK(accounts.araCalls == 1);
        CHECK(accounts.lastAra.username == "aqua2");
        CHECK(accounts.lastAra.serial == "098f6bcd4621d373cade4e832627b4f6");
        CHECK(session.authenticated());
        CHECK(session.accountId() == 77);
        CHECK(connection.sent.size() == sentBeforeLogin + 1);

        const auto loginAck = DecodeSent(connection.sent.back());
        CHECK(loginAck.opcode == 0x0C0A);
        const auto expectedWorlds = TW::EncodeWorldListPayload(worlds.snapshot());
        CHECK(expectedWorlds.ok());
        if (expectedWorlds.ok()) CHECK(loginAck.payload == expectedWorlds.value());
    }

    {
        Tests::FakeConnection connection;
        Tests::FakeAccountRepository accounts;
        accounts.next = Login::AuthResult{Login::AuthStatus::Accepted, 88};
        auto worlds = Worlds();
        Login::Session session(connection, accounts, worlds, 291);
        SelectAra(session);

        session.OnFrame(Protocol::Frame{
            ARA::kRegionalLoginRequestWire,
            LoginPayload("provider-user", "provider-token-field")});

        CHECK(!connection.closed);
        CHECK(accounts.calls == 1);
        CHECK(accounts.last.username == "provider-user");
        CHECK(accounts.last.serial == "provider-token-field");
        CHECK(session.authenticated());
        CHECK(session.accountId() == 88);
        CHECK(DecodeSent(connection.sent.back()).opcode == 0x0C0A);
    }

    {
        Tests::FakeConnection connection;
        Tests::FakeAccountRepository accounts;
        accounts.next = Login::AuthResult{Login::AuthStatus::Accepted, 91};
        Tests::FakeWorldTransferBroker transfers;
        transfers.endpoint = Login::WorldEndpoint{
            0, TW::WorldStatus::Low, "127.0.0.1", 9110};
        auto worlds = Worlds();
        Login::Session session(connection, accounts, worlds, 291, {}, &transfers, 0x4321);
        SelectAra(session);
        session.OnFrame(Protocol::Frame{
            ARA::kRegionalLoginRequestWire,
            LoginPayload("aqua2", "provider-token-field", "Original")});
        CHECK(session.authenticated());

        session.OnFrame(Protocol::Frame{TW::kWorldSelectRequest.wire, ByteVector{0}});

        CHECK(!connection.closed);
        CHECK(transfers.findCalls == 1);
        CHECK(transfers.prepareCalls == 0);
        CHECK(transfers.araPrepareCalls == 1);
        CHECK(transfers.lastWorldId == 0);
        CHECK(transfers.lastClientHandle == 0x4321);
        CHECK(transfers.lastAccountId == 91);
        CHECK(transfers.lastUserId == "aqua2");
        CHECK(transfers.lastSpawnApps == "Original");
        CHECK(transfers.lastGuid == transfers.nextValidation);

        const auto ack = DecodeSent(connection.sent.back());
        CHECK(ack.opcode == TW::kWorldSelectAck.wire);
        CHECK(ack.payload.size() == TW::kWorldSelectAckPayloadSize);
        if (ack.payload.size() == TW::kWorldSelectAckPayloadSize) {
            CHECK(ack.payload[0] == static_cast<Byte>(TW::WorldStatus::Low));
            const std::string host = "127.0.0.1";
            CHECK(std::equal(host.begin(), host.end(), ack.payload.begin() + 1));
            CHECK(ack.payload[17] == 0x96);
            CHECK(ack.payload[18] == 0x23);
            CHECK(std::equal(
                transfers.nextValidation.begin(),
                transfers.nextValidation.end(),
                ack.payload.begin() + 19));
        }
    }

    struct FailureCase {
        Login::AuthStatus status;
        std::uint16_t nativeCode;
    };
    const std::array<FailureCase, 4> failures{{
        {Login::AuthStatus::Rejected, 0x0045},
        {Login::AuthStatus::Blocked, 0x0047},
        {Login::AuthStatus::LoginDisabled, 0x0048},
        {Login::AuthStatus::BackendUnavailable, 0x0045},
    }};

    for (const auto& item : failures) {
        Tests::FakeConnection connection;
        Tests::FakeAccountRepository accounts;
        accounts.next = Login::AuthResult{item.status, 0};
        auto worlds = Worlds();
        Login::Session session(connection, accounts, worlds, 291);
        SelectAra(session);
        const auto sentBeforeLogin = connection.sent.size();

        session.OnFrame(Protocol::Frame{
            ARA::kRegionalLoginRequestWire,
            LoginPayload("aqua2", "098f6bcd4621d373cade4e832627b4f6")});

        CHECK(!connection.closed);
        CHECK(accounts.calls == 1);
        CHECK(!session.authenticated());
        CHECK(connection.sent.size() == sentBeforeLogin + 1);
        const auto fail = DecodeSent(connection.sent.back());
        CHECK(fail.opcode == 0x0C09);
        CHECK(fail.payload.size() == 2);
        if (fail.payload.size() == 2) {
            const auto code = static_cast<std::uint16_t>(fail.payload[0]) |
                static_cast<std::uint16_t>(fail.payload[1] << 8);
            CHECK(code == item.nativeCode);
        }
    }

    {
        Tests::FakeConnection connection;
        Tests::FakeAccountRepository accounts;
        auto worlds = Worlds();
        Login::Session session(connection, accounts, worlds, 291);
        SelectAra(session);
        const auto sentBefore = connection.sent.size();

        session.OnFrame(Protocol::Frame{
            ARA::kRegionalLoginRequestWire,
            ByteVector(ARA::kUsLoginPayloadSize - 1, 0)});

        CHECK(connection.closed);
        CHECK(accounts.calls == 0);
        CHECK(connection.sent.size() == sentBefore);
    }

    return FinishTests("Ara2016LoginSessionTests");
}
