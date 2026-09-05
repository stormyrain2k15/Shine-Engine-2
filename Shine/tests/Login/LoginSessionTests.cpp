#include "TestSupport.h"
#include "Login/LoginSession.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "FakeAccountRepository.h"
#include "FakeConnection.h"

#include <algorithm>
#include <string>
#include <vector>

using namespace Shine;
using namespace Shine::Login;
using namespace Shine::Protocol;
using namespace Shine::Protocol::TW2012;

namespace {
Frame DecodeSent(const ByteVector& bytes) {
    auto decoded = DecodeFrame(bytes);
    CHECK(decoded.ok());
    return decoded.ok() ? decoded.value() : Frame{};
}

ByteVector FixedLoginPayload(const TwLoginIdentity& id) {
    ByteVector out(kLoginPayloadSize, 0);
    auto put = [&](std::size_t offset, std::size_t width, const std::string& value) {
        CHECK(value.size() <= width);
        std::copy(value.begin(), value.end(), out.begin() + static_cast<std::ptrdiff_t>(offset));
    };
    put(0, kUsernameWidth, id.username);
    put(kUsernameWidth, kSerialWidth, id.serial);
    put(kUsernameWidth + kSerialWidth, kUidWidth, id.uid);
    put(kUsernameWidth + kSerialWidth + kUidWidth, kSidWidth, id.sid);
    return out;
}

LoginSession MakeSession(FakeConnection& conn, FakeAccountRepository& repo,
                         const WorldDirectory& worlds, std::vector<std::string>& logs) {
    return LoginSession(conn, repo, worlds,
        [] { return static_cast<std::uint16_t>(291); },
        [&](const std::string& line) { logs.push_back(line); });
}
}

int main() {
    const WorldDirectory worlds({WorldEntry{1, "Sweet Alliance", WorldStatus::Empty}});

    {
        FakeConnection conn; FakeAccountRepository repo; std::vector<std::string> logs;
        auto session = MakeSession(conn, repo, worlds, logs);
        session.OnConnected();
        CHECK(session.state() == LoginSessionState::SeedSent);
        CHECK(conn.sent.size() == 1);
        auto frame = DecodeSent(conn.sent[0]);
        CHECK(frame.opcode == kSeedAck.wire);
        CHECK(frame.payload == ByteVector{0x23, 0x01});
        CHECK(repo.calls == 0);
        CHECK(!conn.closed);
    }

    {
        FakeConnection conn; FakeAccountRepository repo; std::vector<std::string> logs;
        auto session = MakeSession(conn, repo, worlds, logs);
        session.OnConnected();
        session.OnFrame(Frame{kTwLoginRequest.wire, ByteVector(kLoginPayloadSize, 0)});
        CHECK(conn.closed);
        CHECK(repo.calls == 0);
        CHECK(session.state() == LoginSessionState::Closed);
    }

    {
        FakeConnection conn; FakeAccountRepository repo; std::vector<std::string> logs;
        auto session = MakeSession(conn, repo, worlds, logs);
        session.OnConnected();
        session.OnFrame(Frame{kVersionRequest.wire, {}});
        CHECK(!conn.closed);
        CHECK(session.state() == LoginSessionState::AwaitingLogin);
        CHECK(conn.sent.size() == 2);
        auto ack = DecodeSent(conn.sent[1]);
        CHECK(ack.opcode == kVersionAllowedAck.wire);
        CHECK(ack.payload == ByteVector{0x01, 0x00});
        session.OnFrame(Frame{kVersionRequest.wire, {}});
        CHECK(conn.closed);
    }

    {
        FakeConnection conn; FakeAccountRepository repo;
        repo.next = AuthResult{AuthStatus::Accepted, 42};
        std::vector<std::string> logs;
        auto session = MakeSession(conn, repo, worlds, logs);
        session.OnConnected();
        session.OnFrame(Frame{kXTrapRequest.wire, {0xDE, 0xAD}});
        CHECK(!conn.closed);
        CHECK(DecodeSent(conn.sent.back()).opcode == kXTrapAck.wire);
        session.OnFrame(Frame{kVersionRequest.wire, {}});

        TwLoginIdentity identity{"crystal", "secret-serial", "secret-uid", "secsid"};
        session.OnFrame(Frame{kTwLoginRequest.wire, FixedLoginPayload(identity)});
        CHECK(repo.calls == 1);
        CHECK(repo.last.username == "crystal");
        CHECK(repo.last.serial == "secret-serial");
        CHECK(session.accountId() == 42);
        CHECK(session.state() == LoginSessionState::WorldListSent);
        CHECK(!conn.closed);
        auto worldList = DecodeSent(conn.sent.back());
        CHECK(worldList.opcode == kLoginAck.wire);
        const ByteVector expected{0x01,0x01,'S','w','e','e','t',' ','A','l','l','i','a','n','c','e',0,0,0x02};
        CHECK(worldList.payload == expected);

        std::string joined;
        for (const auto& line : logs) joined += line + "\n";
        CHECK(joined.find("secret-serial") == std::string::npos);
        CHECK(joined.find("secret-uid") == std::string::npos);
        CHECK(joined.find("secsid") == std::string::npos);
    }

    {
        struct Case { AuthStatus status; LoginError error; };
        const Case cases[] = {
            {AuthStatus::Rejected, LoginError::InvalidIDOrPassword},
            {AuthStatus::Blocked, LoginError::Blocked},
            {AuthStatus::LoginDisabled, LoginError::WorldServersDownForMaintenance},
            {AuthStatus::BackendUnavailable, LoginError::DatabaseError},
        };
        for (const auto& c : cases) {
            FakeConnection conn; FakeAccountRepository repo;
            repo.next = AuthResult{c.status, 0};
            std::vector<std::string> logs;
            auto session = MakeSession(conn, repo, worlds, logs);
            session.OnConnected();
            session.OnFrame(Frame{kVersionRequest.wire, {}});
            TwLoginIdentity identity{"user", "pass", "uid", "sid"};
            session.OnFrame(Frame{kTwLoginRequest.wire, FixedLoginPayload(identity)});
            CHECK(session.state() == LoginSessionState::AwaitingLogin);
            CHECK(!conn.closed);
            auto failure = DecodeSent(conn.sent.back());
            CHECK(failure.opcode == kLoginFailAck.wire);
            CHECK(failure.payload == EncodeLoginError(c.error));
        }
    }

    {
        FakeConnection conn; FakeAccountRepository repo;
        repo.next = AuthResult{AuthStatus::Accepted, 7};
        std::vector<std::string> logs;
        auto session = MakeSession(conn, repo, worlds, logs);
        session.OnConnected();
        session.OnFrame(Frame{kVersionRequest.wire, {}});
        TwLoginIdentity identity{"user", "pass", "uid", "sid"};
        session.OnFrame(Frame{kTwLoginRequest.wire, FixedLoginPayload(identity)});
        const auto before = conn.sent.size();
        session.OnFrame(Frame{kWorldStatusRequest.wire, {}});
        CHECK(conn.sent.size() == before + 1);
        CHECK(DecodeSent(conn.sent.back()).opcode == kWorldStatusAck.wire);

        const auto afterStatus = conn.sent.size();
        session.OnFrame(Frame{kXTrapRequest.wire, {}});
        CHECK(!conn.closed);
        CHECK(conn.sent.size() == afterStatus + 1);
        CHECK(DecodeSent(conn.sent.back()).opcode == kXTrapAck.wire);
    }

    return FinishTests("LoginSessionTests");
}
