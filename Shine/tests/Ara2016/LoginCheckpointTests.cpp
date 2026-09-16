#include "TestSupport.h"
#include "Protocol/Ara2016/LoginPackets.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"
#include "TW2012/Login/Session.h"
#include "TW2012/FakeAccountRepository.h"
#include "TW2012/FakeConnection.h"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace {
using namespace Shine;
using namespace Shine::Protocol;
using namespace Shine::Protocol::Ara2016;
using namespace Shine::Protocol::TW2012;
using namespace Shine::TW2012;
using namespace Shine::TW2012::Tests;

Frame DecodeSent(const ByteVector& bytes) {
    auto decoded = DecodeFrame(bytes);
    CHECK(decoded.ok());
    return decoded.ok() ? decoded.value() : Frame{};
}

Login::WorldDirectory Worlds() {
    return Login::WorldDirectory({WorldEntry{0, "Sweet Alliance", WorldStatus::Empty}});
}

ByteVector VersionPayload(std::string_view stamp, Byte tail = 0xA5) {
    ByteVector payload(kVersionCheckPayloadSize, tail);
    CHECK(stamp.size() + 1 <= payload.size());
    std::copy(stamp.begin(), stamp.end(), payload.begin());
    payload[stamp.size()] = 0;
    return payload;
}

std::string HexBytes(ByteView bytes) {
    std::ostringstream text;
    text << std::hex << std::uppercase << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i != 0) text << '-';
        text << std::setw(2) << static_cast<unsigned>(bytes[i]);
    }
    return text.str();
}
}

int main() {
    static_assert(kClientVersionCheckWire == 0x0C65);
    static_assert(kClientWrongVersionAckWire == 0x0C66);
    static_assert(kClientRightVersionAckWire == 0x0C67);
    static_assert(kRegionalLoginRequestWire == 0x0C68);
    static_assert(kVersionCheckPayloadSize == 64);
    static_assert(kRegionalLoginPayloadSize == 316);

    {
        const auto payload = VersionPayload(kExpectedBuildStamp, 0xCD);
        const auto parsed = ParseVersionCheckRequest(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) CHECK(parsed.value().buildStamp == kExpectedBuildStamp);

        auto shortPayload = payload;
        shortPayload.pop_back();
        CHECK(!ParseVersionCheckRequest(shortPayload).ok());

        auto longPayload = payload;
        longPayload.push_back(0);
        CHECK(!ParseVersionCheckRequest(longPayload).ok());
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        auto worlds = Worlds();
        std::vector<std::string> logs;
        Login::Session session(connection, accounts, worlds, 291,
            [&](const std::string& line) { logs.push_back(line); });
        session.OnConnected();
        const auto sentBefore = connection.sent.size();

        session.OnFrame(Frame{kClientVersionCheckWire, VersionPayload(kExpectedBuildStamp, 0xF8)});

        CHECK(!connection.closed);
        CHECK(accounts.calls == 0);
        CHECK(!session.authenticated());
        CHECK(connection.sent.size() == sentBefore + 1);
        const auto ack = DecodeSent(connection.sent.back());
        CHECK(ack.opcode == kClientRightVersionAckWire);
        CHECK(ack.payload == ByteVector({0}));
        CHECK(std::any_of(logs.begin(), logs.end(), [](const std::string& line) {
            return line == "Ara 2016 build accepted version=20160118121313";
        }));

        ByteVector regional(kRegionalLoginPayloadSize);
        for (std::size_t i = 0; i < regional.size(); ++i) {
            regional[i] = static_cast<Byte>(i & 0xFFU);
        }
        const auto regionalHex = HexBytes(regional);
        const auto sentBeforeCapture = connection.sent.size();
        session.OnFrame(Frame{kRegionalLoginRequestWire, regional});

        CHECK(!connection.closed);
        CHECK(accounts.calls == 0);
        CHECK(!session.authenticated());
        CHECK(connection.sent.size() == sentBeforeCapture);
        CHECK(std::any_of(logs.begin(), logs.end(), [&](const std::string& line) {
            return line == "ARA2016 REGIONAL LOGIN CAPTURE payload=316 plaintext=" + regionalHex;
        }));
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        auto worlds = Worlds();
        Login::Session session(connection, accounts, worlds, 291);
        session.OnConnected();
        session.OnFrame(Frame{kClientVersionCheckWire, ByteVector(63, 0)});
        CHECK(connection.closed);
        CHECK(accounts.calls == 0);
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        auto worlds = Worlds();
        Login::Session session(connection, accounts, worlds, 291);
        session.OnConnected();
        session.OnFrame(Frame{kClientVersionCheckWire, VersionPayload("20160118121314", 0x7E)});
        CHECK(connection.closed);
        CHECK(accounts.calls == 0);
    }

    {
        FakeConnection connection;
        FakeAccountRepository accounts;
        auto worlds = Worlds();
        Login::Session session(connection, accounts, worlds, 291);
        session.OnConnected();
        session.OnFrame(Frame{kVersionRequest.wire, {0x12, 0x34}});
        CHECK(!connection.closed);
        const auto ack = DecodeSent(connection.sent.back());
        CHECK(ack.opcode == kVersionAllowedAck.wire);
        CHECK(ack.payload == ByteVector({1, 0}));
    }

    return Shine::Tests::Finish();
}
