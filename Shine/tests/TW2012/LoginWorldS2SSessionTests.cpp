#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/Login/WorldManagerS2SSession.h"

int main() {
    using namespace Shine;
    using namespace Shine::Protocol;
    using namespace Shine::Protocol::TW2012;
    using namespace Shine::TW2012::Login;

    WorldManagerS2SSession session;
    CHECK(!session.authenticated());

    const auto ready = session.OnAccepted();
    CHECK(ready.ok());
    if (ready.ok()) {
        CHECK(ready.value().opcode == kS2SConnectionReady.wire);
        CHECK(ready.value().payload.empty());
        const auto raw = EncodeFrame(ready.value());
        CHECK(raw.ok());
        if (raw.ok()) CHECK(raw.value() == ByteVector({0x02, 0x01, 0x08}));
    }

    const S2SConnectionRequest wmRequest{
        .echoData = 0,
        .serverToId = 4,
        .serverFromId = 5,
        .serverFromWorldNum = 0,
        .serverFromZoneNum = 0,
    };
    const auto requestPayload = EncodeS2SConnectionRequest(wmRequest);
    CHECK(requestPayload == ByteVector({0x00, 0x04, 0x05, 0x00, 0x00, 0x09, 0x00}));
    const auto requestRaw = EncodeFrame(Frame{kS2SConnectionRequest.wire, requestPayload});
    CHECK(requestRaw.ok());
    if (requestRaw.ok()) {
        CHECK(requestRaw.value() == ByteVector({
            0x09, 0x02, 0x08, 0x00, 0x04, 0x05, 0x00, 0x00, 0x09, 0x00}));
    }

    const auto ack = session.OnFrame(Frame{kS2SConnectionRequest.wire, requestPayload});
    CHECK(ack.ok());
    CHECK(session.authenticated());
    if (session.remoteIdentity().has_value()) {
        CHECK(session.remoteIdentity()->serverId == 5);
        CHECK(session.remoteIdentity()->worldId == 0);
        CHECK(session.remoteIdentity()->zoneId == 0);
    }
    if (ack.ok()) {
        CHECK(ack.value().has_value());
        if (ack.value().has_value()) {
            CHECK(ack.value()->opcode == kS2SConnectionAck.wire);
            CHECK(ack.value()->payload == ByteVector({0x00, 0x00, 0x00}));
            const auto raw = EncodeFrame(*ack.value());
            CHECK(raw.ok());
            if (raw.ok()) CHECK(raw.value() == ByteVector({0x05, 0x03, 0x08, 0x00, 0x00, 0x00}));
        }
    }

    const auto heartbeat = session.OnFrame(Frame{kS2SHeartbeatRequest.wire, {}});
    CHECK(heartbeat.ok());
    if (heartbeat.ok()) {
        CHECK(heartbeat.value().has_value());
        if (heartbeat.value().has_value()) {
            CHECK(heartbeat.value()->opcode == kS2SHeartbeatAck.wire);
            CHECK(heartbeat.value()->payload.empty());
            const auto raw = EncodeFrame(*heartbeat.value());
            CHECK(raw.ok());
            if (raw.ok()) CHECK(raw.value() == ByteVector({0x02, 0x05, 0x08}));
        }
    }

    const auto heartbeatAck = session.OnFrame(Frame{kS2SHeartbeatAck.wire, {}});
    CHECK(heartbeatAck.ok());
    if (heartbeatAck.ok()) CHECK(!heartbeatAck.value().has_value());

    const auto unknown = session.OnFrame(Frame{0x1234, ByteVector{0xAA, 0xBB}});
    CHECK(unknown.ok());
    if (unknown.ok()) CHECK(!unknown.value().has_value());

    WorldManagerS2SSession wrongSource;
    CHECK(wrongSource.OnAccepted().ok());
    const S2SConnectionRequest zoneRequest{
        .echoData = 0,
        .serverToId = 4,
        .serverFromId = 6,
        .serverFromWorldNum = 0,
        .serverFromZoneNum = 0,
    };
    CHECK(!wrongSource.OnFrame(Frame{
        kS2SConnectionRequest.wire,
        EncodeS2SConnectionRequest(zoneRequest)}).ok());
    CHECK(!wrongSource.authenticated());

    return FinishTests("TW2012LoginWorldS2SSessionTests");
}
