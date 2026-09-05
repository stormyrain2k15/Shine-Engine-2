#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/CharacterLoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"

int main() {
    using namespace Shine::Protocol::TW2012;

    CHECK(kCharacterLoginRequest.wire == 0x1001);
    CHECK(kCharacterLoginFailAck.wire == 0x1002);
    CHECK(kCharacterLoginAck.wire == 0x1003);

    const Shine::ByteVector requestPayload{0x02};
    auto request = ParseCharacterLoginRequest(requestPayload);
    CHECK(request.ok());
    if (request.ok()) CHECK(request.value().slot == 2);
    CHECK(!ParseCharacterLoginRequest({}).ok());
    CHECK(!ParseCharacterLoginRequest(Shine::ByteVector{0x02, 0x00}).ok());

    auto ackPayload = EncodeCharacterLoginAck("127.0.0.1", 9120);
    CHECK(ackPayload.ok());
    if (ackPayload.ok()) {
        CHECK(ackPayload.value() == Shine::ByteVector({
            0x31,0x32,0x37,0x2E,0x30,0x2E,0x30,0x2E,0x31,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
            0xA0,0x23}));
        const Shine::Protocol::Frame ack{kCharacterLoginAck.wire, ackPayload.value()};
        const auto encoded = Shine::Protocol::EncodeFrame(ack);
        CHECK(encoded.ok());
        if (encoded.ok()) {
            CHECK(encoded.value() == Shine::ByteVector({
                0x14,0x03,0x10,
                0x31,0x32,0x37,0x2E,0x30,0x2E,0x30,0x2E,0x31,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                0xA0,0x23}));
        }
    }
    CHECK(!EncodeCharacterLoginAck("", 9120).ok());
    CHECK(!EncodeCharacterLoginAck("12345678901234567", 9120).ok());
    CHECK(!EncodeCharacterLoginAck("127.0.0.1", 0).ok());

    const auto failPayload = EncodeCharacterLoginFailure(0x0143);
    CHECK(failPayload == Shine::ByteVector({0x43, 0x01}));
    const Shine::Protocol::Frame fail{kCharacterLoginFailAck.wire, failPayload};
    const auto encodedFail = Shine::Protocol::EncodeFrame(fail);
    CHECK(encodedFail.ok());
    if (encodedFail.ok()) {
        CHECK(encodedFail.value() == Shine::ByteVector({0x04,0x02,0x10,0x43,0x01}));
    }

    return FinishTests("TW2012CharacterLoginPacketTests");
}
