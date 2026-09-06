#include "TestSupport.h"
#include "Protocol/TW2012/MidPackets.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/Zone/MidBootstrapSession.h"

#include <algorithm>
#include <array>
#include <optional>
#include <vector>

using namespace Shine;
using namespace Shine::Protocol;
using namespace Shine::Protocol::TW2012;
using Shine::TW2012::Zone::kRetailWorldManagerSessionCount;
using Shine::TW2012::Zone::MidBootstrapSession;

namespace {
MidName3 Name(const char* text) {
    auto name = MakeMidName3(text);
    CHECK(name.ok());
    return name.ok() ? name.value() : MidName3{};
}
}

int main() {
    // Healthy TW2012 Zone services establish four parallel WorldManager S2S
    // sessions with the same Zone identity before normal service operation.
    CHECK(kRetailWorldManagerSessionCount == 4);

    const auto hbat2 = Name("MI_HBat2");
    const auto tower1 = Name("MI_Tower01");

    ByteVector requestPayload{0x02, 0x00};
    requestPayload.insert(requestPayload.end(), hbat2.begin(), hbat2.end());
    requestPayload.insert(requestPayload.end(), tower1.begin(), tower1.end());

    auto decoded = DecodeMidGetMapInfoRequest(requestPayload);
    CHECK(decoded.ok());
    if (decoded.ok()) {
        CHECK(decoded.value().mapNames.size() == 2);
        if (decoded.value().mapNames.size() == 2) {
            CHECK(decoded.value().mapNames[0] == hbat2);
            CHECK(decoded.value().mapNames[1] == tower1);
        }
    }

    auto malformed = DecodeMidGetMapInfoRequest(ByteVector{0x01, 0x00});
    CHECK(!malformed.ok());

    MidMapInfo localHbat2;
    localHbat2.mapName = hbat2;
    localHbat2.subFrom = {static_cast<Byte>('0'), 0x00, 0x00, 0x00};
    localHbat2.subTo = {static_cast<Byte>('4'), 0x00, 0x00, 0x00};
    localHbat2.zoneNo = 0;

    MidMapInfo unrequested;
    unrequested.mapName = Name("MI_Slime");
    unrequested.subFrom = {static_cast<Byte>('0'), 0x00, 0x00, 0x00};
    unrequested.subTo = {static_cast<Byte>('4'), 0x00, 0x00, 0x00};
    unrequested.zoneNo = 0;

    MidBootstrapSession session(0, 0, std::vector<MidMapInfo>{localHbat2, unrequested});

    auto connection = session.OnReady(Frame{kS2SConnectionReady.wire, {}});
    CHECK(connection.ok());
    if (connection.ok()) {
        CHECK(connection.value().opcode == kS2SConnectionRequest.wire);
        CHECK(connection.value().payload == ByteVector({0x00, 0x05, 0x06, 0x00, 0x00, 0x0B, 0x00}));
    }

    auto authenticated = session.OnFrame(Frame{kS2SConnectionAck.wire, EncodeS2SConnectionAck(0)});
    CHECK(authenticated.ok());
    if (authenticated.ok()) CHECK(!authenticated.value().has_value());
    CHECK(session.authenticated());

    auto mapInfo = session.OnFrame(Frame{kMidGetMapInfoRequest.wire, requestPayload});
    CHECK(mapInfo.ok());
    CHECK(mapInfo.ok() && mapInfo.value().has_value());
    if (mapInfo.ok() && mapInfo.value().has_value()) {
        const auto& reply = *mapInfo.value();
        CHECK(reply.opcode == kMidGetMapInfoAck.wire);
        CHECK(reply.payload.size() == 24);
        if (reply.payload.size() == 24) {
            CHECK(reply.payload[0] == 0x01);
            CHECK(reply.payload[1] == 0x00);
            CHECK(std::equal(hbat2.begin(), hbat2.end(), reply.payload.begin() + 2));
            CHECK(reply.payload[14] == static_cast<Byte>('0'));
            CHECK(reply.payload[18] == static_cast<Byte>('4'));
            CHECK(reply.payload[22] == 0x00);
            CHECK(reply.payload[23] == 0x00);
        }
    }

    auto heartbeat = session.OnFrame(Frame{kS2SHeartbeatRequest.wire, {}});
    CHECK(heartbeat.ok());
    CHECK(heartbeat.ok() && heartbeat.value().has_value());
    if (heartbeat.ok() && heartbeat.value().has_value()) {
        CHECK(heartbeat.value()->opcode == kS2SHeartbeatAck.wire);
        CHECK(heartbeat.value()->payload.empty());
    }

    auto unknown = session.OnFrame(Frame{0xFFFF, ByteVector{0x12, 0x34}});
    CHECK(unknown.ok());
    if (unknown.ok()) CHECK(!unknown.value().has_value());

    return FinishTests("TW2012MidBootstrapSessionTests");
}
