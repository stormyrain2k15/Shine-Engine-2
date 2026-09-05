#include "TestSupport.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/ZoneS2SPackets.h"

#include <string>

using namespace Shine;
using namespace Shine::Protocol::TW2012;

namespace {

void PutText(std::span<Byte> target, std::string_view text) {
    for (std::size_t i = 0; i < target.size() && i < text.size(); ++i) {
        target[i] = static_cast<Byte>(text[i]);
    }
}

}

int main() {
    CHECK(kCharacterDataRequest.wire == 0x1004);
    CHECK(kCharacterDataAck.wire == 0x1005);
    CHECK(kCharacterDataFailAck.wire == 0x1006);
    CHECK(kCharacterDataBaseCommand.wire == 0x1007);
    CHECK(kCharacterDataShapeCommand.wire == 0x1008);

    CHECK(kCharacterBaseDataSize == 97);
    CHECK(kCharacterShapeDataSize == 4);
    CHECK(kCharacterDataRequestPayloadSize == 6);
    CHECK(kCharacterDataBasePayloadSize == 99);
    CHECK(kCharacterDataShapePayloadSize == 6);
    CHECK(kCharacterDataAckPayloadSize == 2);

    CharacterDataRequest request{.sessionHandle = 0x1234, .charNo = 18};
    auto requestBytes = EncodeCharacterDataRequest(request);
    CHECK(requestBytes == ByteVector({0x34, 0x12, 0x12, 0x00, 0x00, 0x00}));
    auto decodedRequest = DecodeCharacterDataRequest(requestBytes);
    CHECK(decodedRequest.ok());
    if (decodedRequest.ok()) {
        CHECK(decodedRequest.value().sessionHandle == 0x1234);
        CHECK(decodedRequest.value().charNo == 18);
    }
    CHECK(!DecodeCharacterDataRequest(ByteVector(5, 0)).ok());

    CharacterBaseData base;
    base.characterRegistrationNumber = 0x11223344u;
    PutText(base.characterId, "LizzieBorden");
    base.slot = 2;
    base.level = 126;
    base.experience = 0x0102030405060708ULL;
    base.currentPowerStone = 0x1112;
    base.currentGuardStone = 0x1314;
    base.currentHpStone = 0x1516;
    base.currentSpStone = 0x1718;
    base.currentHp = 0x21222324u;
    base.currentSp = 0x31323334u;
    base.fame = 0x41424344u;
    base.cen = 0x5152535455565758ULL;
    PutText(base.currentMap, "Adl");
    base.x = 0x61626364u;
    base.y = 0x71727374u;
    base.direction = 0x81;
    base.strength = 1;
    base.constitute = 2;
    base.dexterity = 3;
    base.intelligence = 4;
    base.mentalPower = 5;
    base.redistributePoint = 6;
    base.pkYellowTime = 7;
    base.pkCount = 0x91929394u;
    base.prisonMinutes = 0xA1A2;
    base.adminLevel = 0xB1;
    base.flags = 0xC1C2C3C4u;

    auto baseBytes = EncodeCharacterBaseData(base);
    CHECK(baseBytes.size() == 97);
    CHECK(baseBytes[0] == 0x44 && baseBytes[3] == 0x11);
    CHECK(baseBytes[4] == static_cast<Byte>('L'));
    CHECK(baseBytes[20] == 2);
    CHECK(baseBytes[21] == 126);
    CHECK(baseBytes[22] == 0x08 && baseBytes[29] == 0x01);
    CHECK(baseBytes[30] == 0x12 && baseBytes[31] == 0x11);
    CHECK(baseBytes[32] == 0x14 && baseBytes[33] == 0x13);
    CHECK(baseBytes[34] == 0x16 && baseBytes[35] == 0x15);
    CHECK(baseBytes[36] == 0x18 && baseBytes[37] == 0x17);
    CHECK(baseBytes[38] == 0x24 && baseBytes[41] == 0x21);
    CHECK(baseBytes[42] == 0x34 && baseBytes[45] == 0x31);
    CHECK(baseBytes[46] == 0x44 && baseBytes[49] == 0x41);
    CHECK(baseBytes[50] == 0x58 && baseBytes[57] == 0x51);
    CHECK(baseBytes[58] == static_cast<Byte>('A'));
    CHECK(baseBytes[69] == 0);
    CHECK(baseBytes[70] == 0x64 && baseBytes[73] == 0x61);
    CHECK(baseBytes[74] == 0x74 && baseBytes[77] == 0x71);
    CHECK(baseBytes[78] == 0x81);
    CHECK(baseBytes[79] == 1 && baseBytes[84] == 6);
    CHECK(baseBytes[85] == 7);
    CHECK(baseBytes[86] == 0x94 && baseBytes[89] == 0x91);
    CHECK(baseBytes[90] == 0xA2 && baseBytes[91] == 0xA1);
    CHECK(baseBytes[92] == 0xB1);
    CHECK(baseBytes[93] == 0xC4 && baseBytes[96] == 0xC1);

    auto decodedBase = DecodeCharacterBaseData(baseBytes);
    CHECK(decodedBase.ok());
    if (decodedBase.ok()) {
        CHECK(decodedBase.value().characterRegistrationNumber == base.characterRegistrationNumber);
        CHECK(decodedBase.value().characterId == base.characterId);
        CHECK(decodedBase.value().slot == base.slot);
        CHECK(decodedBase.value().level == base.level);
        CHECK(decodedBase.value().experience == base.experience);
        CHECK(decodedBase.value().currentHp == base.currentHp);
        CHECK(decodedBase.value().currentSp == base.currentSp);
        CHECK(decodedBase.value().currentMap == base.currentMap);
        CHECK(decodedBase.value().x == base.x);
        CHECK(decodedBase.value().y == base.y);
        CHECK(decodedBase.value().flags == base.flags);
    }
    CHECK(!DecodeCharacterBaseData(ByteVector(96, 0)).ok());

    CharacterShapeData shape{
        .race = 2,
        .classId = 17,
        .gender = 1,
        .hairType = 3,
        .hairColor = 4,
        .faceShape = 5,
    };
    auto shapeBytes = EncodeCharacterShapeData(shape);
    CHECK(shapeBytes == ByteVector({static_cast<Byte>(2 | (17 << 2) | 0x80), 3, 4, 5}));
    auto decodedShape = DecodeCharacterShapeData(shapeBytes);
    CHECK(decodedShape.ok());
    if (decodedShape.ok()) {
        CHECK(decodedShape.value().race == 2);
        CHECK(decodedShape.value().classId == 17);
        CHECK(decodedShape.value().gender == 1);
        CHECK(decodedShape.value().hairType == 3);
        CHECK(decodedShape.value().hairColor == 4);
        CHECK(decodedShape.value().faceShape == 5);
    }
    CHECK(!DecodeCharacterShapeData(ByteVector(3, 0)).ok());

    auto baseResponse = EncodeCharacterDataBaseResponse(0x2222, base);
    CHECK(baseResponse.size() == 99);
    CHECK(baseResponse[0] == 0x22 && baseResponse[1] == 0x22);
    auto decodedBaseResponse = DecodeCharacterDataBaseResponse(baseResponse);
    CHECK(decodedBaseResponse.ok());
    if (decodedBaseResponse.ok()) {
        CHECK(decodedBaseResponse.value().sessionHandle == 0x2222);
        CHECK(decodedBaseResponse.value().base.characterId == base.characterId);
    }

    auto shapeResponse = EncodeCharacterDataShapeResponse(0x2222, shape);
    CHECK(shapeResponse.size() == 6);
    auto decodedShapeResponse = DecodeCharacterDataShapeResponse(shapeResponse);
    CHECK(decodedShapeResponse.ok());
    if (decodedShapeResponse.ok()) {
        CHECK(decodedShapeResponse.value().sessionHandle == 0x2222);
        CHECK(decodedShapeResponse.value().shape.classId == 17);
    }

    auto charAck = EncodeCharacterDataAck(0x2222);
    CHECK(charAck == ByteVector({0x22, 0x22}));
    auto decodedCharAck = DecodeCharacterDataAck(charAck);
    CHECK(decodedCharAck.ok() && decodedCharAck.value() == 0x2222);

    ZoneRouteHeader route{.playerHandle = 1, .registrationNumber = 2};
    auto routedBase = EncodeRoutedZonePayload(route, baseBytes);
    auto routedShape = EncodeRoutedZonePayload(route, shapeBytes);
    auto routedAck = EncodeRoutedZonePayload(route, EncodeZoneCharacterDataAck(0));
    CHECK(routedBase.size() == 103);
    CHECK(routedShape.size() == 10);
    CHECK(routedAck.size() == 8);

    return FinishTests("TW2012CharacterDataPacketTests");
}
