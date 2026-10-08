#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <array>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>

using namespace Shine;
using namespace Shine::Protocol::TW2012;

namespace {

std::string ToHex(ByteView bytes) {
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (const auto byte : bytes) {
        out << std::setw(2) << static_cast<unsigned>(byte);
    }
    return out.str();
}

ByteVector FromHex(const std::string& hex) {
    ByteVector out;
    out.reserve(hex.size() / 2U);
    for (std::size_t i = 0; i + 1U < hex.size(); i += 2U) {
        const auto value = static_cast<unsigned>(std::stoul(hex.substr(i, 2U), nullptr, 16));
        out.push_back(static_cast<Byte>(value));
    }
    return out;
}

}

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

    ByteVector legacyMapLogin(kMapLoginChecksumOffset, 0x00);
    legacyMapLogin[0] = 0x01;
    const std::string legacyCharacterId = "aqua2";
    for (std::size_t i = 0; i < legacyCharacterId.size(); ++i) {
        legacyMapLogin[kMapLoginCharacterIdOffset + i] =
            static_cast<Byte>(legacyCharacterId[i]);
    }
    auto parsedLegacyMapLogin = ParseMapLoginRequest(legacyMapLogin);
    CHECK(parsedLegacyMapLogin.ok());
    if (parsedLegacyMapLogin.ok()) {
        CHECK(parsedLegacyMapLogin.value().worldManagerHandle == 1);
        CHECK(parsedLegacyMapLogin.value().characterIdText == "aqua2");
        CHECK(parsedLegacyMapLogin.value().checksum.empty());
    }

    // Both supported wire layouts are exact: never accept a truncated
    // legacy request, an extra legacy byte, or a partial checksum trailer.
    ByteVector truncatedLegacyMapLogin(kMapLoginChecksumOffset - 1U, 0x00);
    CHECK(!ParseMapLoginRequest(truncatedLegacyMapLogin).ok());

    ByteVector extendedLegacyMapLogin(kMapLoginChecksumOffset + 1U, 0x00);
    CHECK(!ParseMapLoginRequest(extendedLegacyMapLogin).ok());

    ByteVector partialChecksumMapLogin(kMapLoginRequestPayloadSize - 2U, 0x00);
    CHECK(!ParseMapLoginRequest(partialChecksumMapLogin).ok());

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

    // Successful TW retail Zone trace at 93.461564 -> 93.607807 before 0x1802.
    // BASE and SHAPE are dynamic; the remaining payloads are the observed Aqua
    // level-1 bootstrap baseline used to test the missing pre-MAP_LOGIN_ACK fanout.
    const auto retailBaseBytes = FromHex(
        "190000004171756100000000000000000000000001010000000000000000000000000b000f00e703"
        "0000e7030000000000000000000000000000526f754e00000000000000005b1700009c1400000000"
        "0000000000000000000000000000000000");
    auto retailBase = DecodeCharacterBaseData(retailBaseBytes);
    CHECK(retailBase.ok());

    const auto retailShapeBytes = FromHex("43000001");
    auto retailShape = DecodeCharacterShapeData(retailShapeBytes);
    CHECK(retailShape.ok());

    if (retailBase.ok() && retailShape.ok()) {
        const auto bootstrap = BuildRetailMapLoginBootstrapFrames(
            retailBase.value(), retailShape.value());
        CHECK(bootstrap.size() == 15);

        const std::array<std::string, 15> expectedWire{
            "633810190000004171756100000000000000000000000001010000000000000000000000000b000f00e7030000e7030000000000000000000000000000526f754e00000000000000005b1700009c14000000000000000000000000000000000000000000",
            "06391043000001",
            "083a10190000000100",
            "083b10190000000000",
            "08ce10190000000000",
            "08d710190000000000",
            "603d1000030700190000000700b80b00000000000000000000cc0b00000000000000000000606d00000000000000000000616d00000000000000000000497100000000000000000000167200000000000000000000177200000000000000000000",
            "043e100000",
            "a64710050905180024dc050000000000000000000000000a047cc133a90100180124dd050000000000000000000000000a087cc133a90100180224de050000000000000000000000000a0c7cc133a901000c0324b3b30000000000000000480424941100000000000000ffff00000000ffff00000000ffff00000000ffff0000000000000000000000000000000000ffffffffffffffffff000000000000000a147cc133a90100",
            "4e4710010805480c20d60600000000000000ffff00000000ffff00000000ffff00000000ffff0000000000000000000000000000000000ffffffffffffffffff000000000000000a007cc133a90100",
            "054710000f2d",
            "084910000000000000",
            "044a100000",
            "064810ffffffff",
            "12de1000000000000000001027000000000000",
        };

        for (std::size_t i = 0; i < bootstrap.size(); ++i) {
            auto encoded = Shine::Protocol::EncodeFrame(bootstrap[i]);
            CHECK(encoded.ok());
            if (encoded.ok()) CHECK(ToHex(encoded.value()) == expectedWire[i]);
        }
    }

    return FinishTests("TW2012ZonePacketTests");
}
