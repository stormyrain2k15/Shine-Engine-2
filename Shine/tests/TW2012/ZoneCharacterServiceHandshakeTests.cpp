#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/Zone/CharacterServiceHandshake.h"

using namespace Shine;
using namespace Shine::Protocol::TW2012;
using namespace Shine::TW2012::Zone;

int main() {
    CharacterServiceHandshake handshake(3U, 4U);
    CHECK(!handshake.ready());

    CHECK(!handshake.OnFrame(
        Protocol::Frame{kS2SConnectionAck.wire, ByteVector{0x00U,0x00U,0x00U}}).ok());

    auto request = handshake.OnFrame(Protocol::Frame{kS2SConnectionReady.wire, {}});
    CHECK(request.ok());
    if (request.ok()) {
        CHECK(request.value().has_value());
        if (request.value()) {
            CHECK(request.value()->opcode == kS2SConnectionRequest.wire);
            auto decoded = DecodeS2SConnectionRequest(request.value()->payload, 2U);
            CHECK(decoded.ok());
            if (decoded.ok()) {
                CHECK(decoded.value().serverToId == 2U);
                CHECK(decoded.value().serverFromId == 6U);
                CHECK(decoded.value().serverFromWorldNum == 3U);
                CHECK(decoded.value().serverFromZoneNum == 4U);
                CHECK(decoded.value().key == 8U);
            }
            auto encoded = Protocol::EncodeFrame(*request.value());
            CHECK(encoded.ok());
            if (encoded.ok()) {
                CHECK(encoded.value() == ByteVector({
                    0x09U,0x02U,0x08U,
                    0x00U,0x02U,0x06U,0x03U,0x04U,0x08U,0x00U}));
            }
        }
    }
    CHECK(!handshake.ready());

    auto completed = handshake.OnFrame(
        Protocol::Frame{kS2SConnectionAck.wire, ByteVector{0x00U,0x00U,0x00U}});
    CHECK(completed.ok());
    if (completed.ok()) CHECK(!completed.value().has_value());
    CHECK(handshake.ready());

    auto heartbeat = handshake.OnFrame(Protocol::Frame{kS2SHeartbeatRequest.wire, {}});
    CHECK(heartbeat.ok());
    if (heartbeat.ok()) {
        CHECK(heartbeat.value().has_value());
        if (heartbeat.value()) {
            CHECK(heartbeat.value()->opcode == kS2SHeartbeatAck.wire);
            CHECK(heartbeat.value()->payload.empty());
        }
    }

    auto heartbeatAck = handshake.OnFrame(Protocol::Frame{kS2SHeartbeatAck.wire, {}});
    CHECK(heartbeatAck.ok());
    if (heartbeatAck.ok()) CHECK(!heartbeatAck.value().has_value());

    CHECK(!handshake.OnFrame(Protocol::Frame{kS2SConnectionReady.wire, {}}).ok());
    CHECK(!CharacterServiceHandshake(3U, 4U).OnFrame(
        Protocol::Frame{kS2SConnectionReady.wire, ByteVector{0x00U}}).ok());

    return FinishTests("TW2012ZoneCharacterServiceHandshakeTests");
}
