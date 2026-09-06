#include "TestSupport.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <array>
#include <cstdint>
#include <string>

using namespace Shine;
using namespace Shine::Protocol::TW2012;

int main() {
    CHECK(kSeedRequest.normalized == 0x0206);
    CHECK(kSeedRequest.wire == 0x0806);
    CHECK(kSeedAck.wire == 0x0807);
    CHECK(kMapLoginRequest.normalized == 0x0601);
    CHECK(kMapLoginRequest.wire == 0x1801);
    CHECK(kMapLoginAck.normalized == 0x0602);
    CHECK(kMapLoginAck.wire == 0x1802);

    CHECK(ValidateZoneSeedRequest(ByteView{}).ok());

    const std::array<Byte, 1> unexpectedPayload{0x00};
    auto invalid = ValidateZoneSeedRequest(unexpectedPayload);
    CHECK(!invalid.ok());

    auto seed0 = EncodeZoneSeedAck(0);
    CHECK(seed0.ok());
    CHECK(seed0.value().size() == 2);
    CHECK(seed0.value()[0] == 0x00);
    CHECK(seed0.value()[1] == 0x00);

    auto seed498 = EncodeZoneSeedAck(498);
    CHECK(seed498.ok());
    CHECK(seed498.value().size() == 2);
    CHECK(seed498.value()[0] == 0xF2);
    CHECK(seed498.value()[1] == 0x01);

    auto invalidSeed = EncodeZoneSeedAck(499);
    CHECK(!invalidSeed.ok());

    ByteVector mapLoginPayload(kMapLoginRequestPayloadSize, 0x00);
    mapLoginPayload[0] = 0x34;
    mapLoginPayload[1] = 0x12;

    const std::string characterId = "LizzieBorden";
    for (std::size_t i = 0; i < characterId.size(); ++i) {
        mapLoginPayload[kMapLoginCharacterIdOffset + i] =
            static_cast<Byte>(characterId[i]);
    }

    for (std::size_t i = 0; i < kMapLoginChecksumSize; ++i) {
        mapLoginPayload[kMapLoginChecksumOffset + i] =
            static_cast<Byte>((i % 2U) == 0U ? 'a' : '5');
    }

    auto parsedMapLogin = ParseMapLoginRequest(mapLoginPayload);
    CHECK(parsedMapLogin.ok());
    if (parsedMapLogin.ok()) {
        CHECK(parsedMapLogin.value().worldManagerHandle == 0x1234);
        CHECK(parsedMapLogin.value().characterIdText == "LizzieBorden");
        CHECK(parsedMapLogin.value().characterId[0] == static_cast<Byte>('L'));
        CHECK(parsedMapLogin.value().characterId[11] == static_cast<Byte>('n'));
        CHECK(parsedMapLogin.value().characterId[12] == 0x00);
        CHECK(parsedMapLogin.value().checksum.size() == 960);
        CHECK(parsedMapLogin.value().checksum[0] == static_cast<Byte>('a'));
        CHECK(parsedMapLogin.value().checksum[1] == static_cast<Byte>('5'));
        CHECK(parsedMapLogin.value().checksum[959] == static_cast<Byte>('5'));
    }

    ByteVector shortMapLogin(kMapLoginRequestPayloadSize - 1U, 0x00);
    CHECK(!ParseMapLoginRequest(shortMapLogin).ok());

    ByteVector longMapLogin(kMapLoginRequestPayloadSize + 1U, 0x00);
    CHECK(!ParseMapLoginRequest(longMapLogin).ok());

    MapLoginAck ack;
    ack.characterHandle = 0x1234;
    for (std::size_t i = 0; i < ack.parameterData.size(); ++i) {
        ack.parameterData[i] = static_cast<Byte>(i & 0xFFU);
    }
    ack.x = 0x11223344U;
    ack.y = 0x55667788U;

    auto encodedAck = EncodeMapLoginAck(ack);
    CHECK(encodedAck.size() == kMapLoginAckPayloadSize);
    CHECK(encodedAck.size() == 238);
    CHECK(encodedAck[0] == 0x34);
    CHECK(encodedAck[1] == 0x12);
    CHECK(encodedAck[kMapLoginAckParameterOffset] == 0x00);
    CHECK(encodedAck[kMapLoginAckParameterOffset + 1] == 0x01);
    CHECK(encodedAck[kMapLoginAckParameterOffset + 227] == 0xE3);
    CHECK(encodedAck[kMapLoginAckCoordinateOffset + 0] == 0x44);
    CHECK(encodedAck[kMapLoginAckCoordinateOffset + 1] == 0x33);
    CHECK(encodedAck[kMapLoginAckCoordinateOffset + 2] == 0x22);
    CHECK(encodedAck[kMapLoginAckCoordinateOffset + 3] == 0x11);
    CHECK(encodedAck[kMapLoginAckCoordinateOffset + 4] == 0x88);
    CHECK(encodedAck[kMapLoginAckCoordinateOffset + 5] == 0x77);
    CHECK(encodedAck[kMapLoginAckCoordinateOffset + 6] == 0x66);
    CHECK(encodedAck[kMapLoginAckCoordinateOffset + 7] == 0x55);

    return FinishTests("TW2012ZonePacketTests");
}
