#include "TestSupport.h"
#include "Protocol/TW2012/ZoneS2SPackets.h"

#include <array>
#include <string>

using namespace Shine;
using namespace Shine::Protocol::TW2012;

int main() {
    CHECK(kCharacterRegisterNumberRequest.wire == 0x104B);
    CHECK(kCharacterRegisterNumberAck.wire == 0x104C);
    CHECK(kZoneCharacterDataRequest.wire == 0x101C);
    CHECK(kZoneCharacterDataAck.wire == 0x101D);
    CHECK(kZoneCharacterBaseCommand.wire == 0x101F);
    CHECK(kZoneCharacterShapeCommand.wire == 0x1020);

    ZoneRouteHeader route{.playerHandle = 0x1234, .registrationNumber = 0x89ABCDEFu};
    auto routeBytes = EncodeZoneRouteHeader(route);
    CHECK(routeBytes == ByteVector({0x34, 0x12, 0xEF, 0xCD, 0xAB, 0x89}));
    auto decodedRoute = DecodeZoneRouteHeader(routeBytes);
    CHECK(decodedRoute.ok());
    if (decodedRoute.ok()) {
        CHECK(decodedRoute.value().playerHandle == 0x1234);
        CHECK(decodedRoute.value().registrationNumber == 0x89ABCDEFu);
    }
    CHECK(!DecodeZoneRouteHeader(ByteVector(5, 0)).ok());

    ZoneCharacterLoginKey key;
    key.worldManagerHandle = 0x4567;
    const std::string name = "LizzieBorden";
    for (std::size_t i = 0; i < name.size(); ++i) {
        key.characterId[i] = static_cast<Byte>(name[i]);
    }

    auto keyBytes = EncodeZoneCharacterLoginKey(key);
    CHECK(keyBytes.size() == 18);
    CHECK(keyBytes[0] == 0x67 && keyBytes[1] == 0x45);
    CHECK(keyBytes[2] == static_cast<Byte>('L'));
    CHECK(keyBytes[13] == static_cast<Byte>('n'));
    CHECK(keyBytes[14] == 0x00);
    auto decodedKey = DecodeZoneCharacterLoginKey(keyBytes);
    CHECK(decodedKey.ok());
    if (decodedKey.ok()) {
        CHECK(decodedKey.value().worldManagerHandle == 0x4567);
        CHECK(decodedKey.value().characterId == key.characterId);
    }
    CHECK(!DecodeZoneCharacterLoginKey(ByteVector(17, 0)).ok());

    CharacterRegisterNumberAck ack;
    ack.userRegistrationNumber = 0x01020304u;
    ack.characterRegistrationNumber = 0x11223344u;
    ack.login = key;
    auto ackBytes = EncodeCharacterRegisterNumberAck(ack);
    CHECK(ackBytes.size() == 26);
    CHECK(ackBytes[0] == 0x04 && ackBytes[3] == 0x01);
    CHECK(ackBytes[4] == 0x44 && ackBytes[7] == 0x11);
    CHECK(ackBytes[8] == 0x67 && ackBytes[9] == 0x45);
    auto decodedAck = DecodeCharacterRegisterNumberAck(ackBytes);
    CHECK(decodedAck.ok());
    if (decodedAck.ok()) {
        CHECK(decodedAck.value().userRegistrationNumber == 0x01020304u);
        CHECK(decodedAck.value().characterRegistrationNumber == 0x11223344u);
        CHECK(decodedAck.value().login.characterId == key.characterId);
    }
    CHECK(!DecodeCharacterRegisterNumberAck(ByteVector(25, 0)).ok());

    auto routed = EncodeRoutedZonePayload(route, keyBytes);
    CHECK(routed.size() == 24);
    auto split = DecodeRoutedZonePayload(routed, 18);
    CHECK(split.ok());
    if (split.ok()) {
        CHECK(split.value().route.playerHandle == 0x1234);
        CHECK(split.value().route.registrationNumber == 0x89ABCDEFu);
        CHECK(split.value().body == keyBytes);
        CHECK(split.value().trailingBytes.empty());
    }

    auto retailRouted = routed;
    retailRouted.push_back(0x20);
    retailRouted.push_back(0x1A);
    auto retailSplit = DecodeRoutedZonePayload(retailRouted, 18);
    CHECK(retailSplit.ok());
    if (retailSplit.ok()) {
        CHECK(retailSplit.value().route.playerHandle == 0x1234);
        CHECK(retailSplit.value().route.registrationNumber == 0x89ABCDEFu);
        CHECK(retailSplit.value().body == keyBytes);
        CHECK(retailSplit.value().trailingBytes == ByteVector({0x20, 0x1A}));
    }
    CHECK(!DecodeRoutedZonePayload(ByteVector(27, 0), 18).ok());

    auto finalAck = EncodeZoneCharacterDataAck(0xCAFE);
    CHECK(finalAck == ByteVector({0xFE, 0xCA}));
    auto decodedFinalAck = DecodeZoneCharacterDataAck(finalAck);
    CHECK(decodedFinalAck.ok());
    if (decodedFinalAck.ok()) CHECK(decodedFinalAck.value() == 0xCAFE);
    CHECK(!DecodeZoneCharacterDataAck(ByteVector({0x00})).ok());

    return FinishTests("TW2012ZoneS2SPacketTests");
}
