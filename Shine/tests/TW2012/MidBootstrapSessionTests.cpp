#include "TestSupport.h"
#include "Protocol/TW2012/MidPackets.h"
#include "Protocol/TW2012/MiscPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "Protocol/TW2012/ZonePackets.h"
#include "TW2012/Zone/MidBootstrapSession.h"
#include "TW2012/Zone/ServerTimeState.h"

#include <algorithm>
#include <array>
#include <optional>
#include <vector>

using namespace Shine;
using namespace Shine::Protocol;
using namespace Shine::Protocol::TW2012;
using Shine::TW2012::Zone::kRetailWorldManagerSessionCount;
using Shine::TW2012::Zone::MidBootstrapSession;
using Shine::TW2012::Zone::ServerTimeState;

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
    CHECK(authenticated.ok() && authenticated.value().has_value());
    if (authenticated.ok() && authenticated.value().has_value()) {
        const auto& regist = *authenticated.value();
        CHECK(regist.opcode == 0x180F);
        CHECK(regist.payload.size() == kRetailMapRegistrationPayloadSize);
        CHECK(regist.payload.size() == 1292);
        CHECK(regist.payload[0] == 0x56);
        CHECK(regist.payload[1] == 0x00);

        // First retail record is 01 + Name3("Rou") + 00 00.
        CHECK(regist.payload[2] == 0x01);
        CHECK(regist.payload[3] == static_cast<Byte>('R'));
        CHECK(regist.payload[4] == static_cast<Byte>('o'));
        CHECK(regist.payload[5] == static_cast<Byte>('u'));

        // Last retail record is 01 + Name3("RouN") + 00 00.
        const auto last = 2 + (kRetailMapRegistrationRecordCount - 1) * kRetailMapRegistrationRecordSize;
        CHECK(regist.payload[last] == 0x01);
        CHECK(regist.payload[last + 1] == static_cast<Byte>('R'));
        CHECK(regist.payload[last + 2] == static_cast<Byte>('o'));
        CHECK(regist.payload[last + 3] == static_cast<Byte>('u'));
        CHECK(regist.payload[last + 4] == static_cast<Byte>('N'));
        CHECK(regist.payload[last + 13] == 0x00);
        CHECK(regist.payload[last + 14] == 0x00);
    }
    CHECK(session.authenticated());

    const ServerTimeFields authoritativeTime{
        .second = 41,
        .minute = 22,
        .hour = 19,
        .monthDay = 10,
        .month = 8,
        .year = 126,
        .weekDay = 4,
        .yearDay = 252,
        .isDst = 1,
    };
    auto timeUpdate = session.OnFrame(Frame{
        kTimeFromWorld.wire,
        EncodeTimeFromWorld(authoritativeTime)});
    CHECK(timeUpdate.ok());
    CHECK(timeUpdate.ok() && !timeUpdate.value().has_value());
    const auto storedTime = ServerTimeState::Instance().Current();
    CHECK(storedTime.has_value());
    if (storedTime.has_value()) {
        CHECK(storedTime->hour == 19);
        CHECK(storedTime->minute == 22);
        CHECK(storedTime->second == 41);
        CHECK(storedTime->year == 126);
    }

    auto malformedTime = session.OnFrame(Frame{kTimeFromWorld.wire, ByteVector(35, 0)});
    CHECK(!malformedTime.ok());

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
