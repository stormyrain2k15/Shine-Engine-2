#include "TestSupport.h"
#include "Protocol/BK2006/AvatarPackets.h"
#include "Protocol/Shine2005/AvatarPackets.h"
#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/Opcodes.h"

#include <cstdint>
#include <string>
#include <vector>

int main() {
    using namespace Shine;
    using namespace Shine::Protocol::TW2012;

    const ByteVector stormy{
        0x00,
        0x53,0x74,0x6F,0x72,0x6D,0x79,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x41,0x00,0x00,0x01};

    auto parsed = ParseAvatarCreateRequest(stormy);
    CHECK(parsed.ok());
    if (parsed.ok()) {
        CHECK(parsed.value().slot == 0);
        CHECK(parsed.value().name == "Stormy");
        CHECK(parsed.value().race == 1);
        CHECK(parsed.value().classId == 16);
        CHECK(parsed.value().gender == 0);
        CHECK(parsed.value().hair == 0);
        CHECK(parsed.value().hairColor == 0);
        CHECK(parsed.value().face == 1);
    }

    auto shortPacket = stormy;
    shortPacket.pop_back();
    CHECK(!ParseAvatarCreateRequest(shortPacket).ok());

    CHECK(IsCreateClass(1));
    CHECK(IsCreateClass(6));
    CHECK(IsCreateClass(11));
    CHECK(IsCreateClass(16));
    CHECK(IsCreateClass(21));
    CHECK(!IsCreateClass(2));
    CHECK(IsKnownRace(1));
    CHECK(IsKnownRace(2));
    CHECK(IsKnownRace(3));
    CHECK(!IsKnownRace(0));
    CHECK(IsKnownHair(49));
    CHECK(!IsKnownHair(50));
    CHECK(IsKnownHairColor(35));
    CHECK(!IsKnownHairColor(36));
    CHECK(IsKnownFace(29));
    CHECK(!IsKnownFace(30));

    CHECK(kAvatarCreateRequest.wire == 0x1401);
    CHECK(kAvatarCreateFailAck.wire == 0x1404);
    CHECK(kAvatarCreateSuccessAck.wire == 0x1406);

    AvatarInformation avatar;
    avatar.charNo = 1234;
    avatar.name = "Stormy";
    avatar.level = 1;
    avatar.slot = 0;
    avatar.map = "Rou";
    avatar.race = 1;
    avatar.classId = 16;
    avatar.gender = 0;
    avatar.hair = 0;
    avatar.hairColor = 0;
    avatar.face = 1;
    avatar.loginZone = "Rou";
    avatar.x = 7636;
    avatar.y = 4610;

    auto success = EncodeAvatarCreateSuccess(avatar);
    CHECK(success.ok());
    if (success.ok()) {
        const auto& payload = success.value();
        CHECK(payload.size() == 126);
        CHECK(payload[0] == 1);
        CHECK(payload[1] == 0xD2);
        CHECK(payload[2] == 0x04);
        CHECK(payload[3] == 0x00);
        CHECK(payload[4] == 0x00);
        CHECK(payload[25] == 0x01);
        CHECK(payload[26] == 0x00);
        CHECK(payload[27] == 0x00);
        CHECK(payload[45] == 0x41);
        CHECK(payload[46] == 0x00);
        CHECK(payload[47] == 0x00);
        CHECK(payload[48] == 0x01);
    }

    std::vector<AvatarInformation> roster{avatar};
    auto list = EncodeAvatarList(0, roster);
    CHECK(list.ok());
    if (list.ok()) {
        const auto& payload = list.value();
        CHECK(payload.size() == 128);
        CHECK(payload[0] == 0x00);
        CHECK(payload[1] == 0x00);
        CHECK(payload[2] == 0x01);
        CHECK(payload[3] == 0xD2);
        CHECK(payload[4] == 0x04);
        CHECK(payload[27] == 0x01);
        CHECK(payload[28] == 0x00);
        CHECK(payload[29] == 0x00);
        CHECK(payload[47] == 0x41);

        auto bk = Shine::Protocol::BK2006::ConvertAvatarListFromTW2012(payload);
        CHECK(bk.ok());
        if (bk.ok()) {
            const auto& bkPayload = bk.value();
            CHECK(bkPayload.size() == 122);
            CHECK(bkPayload[0] == 0x00);
            CHECK(bkPayload[1] == 0x00);
            CHECK(bkPayload[2] == 0x01);
            CHECK(bkPayload[3 + 0x14] == 0x01);
            CHECK(bkPayload[3 + 0x15] == 0x00);
            CHECK(bkPayload[3 + 0x16] == 0x00);
            CHECK(bkPayload[3 + 0x17] == 'R');
            CHECK(bkPayload[3 + 0x18] == 'o');
            CHECK(bkPayload[3 + 0x19] == 'u');
            CHECK(bkPayload[3 + 0x28] == 0x41);
            CHECK(bkPayload[3 + 0x29] == 0x00);
            CHECK(bkPayload[3 + 0x2A] == 0x00);
            CHECK(bkPayload[3 + 0x2B] == 0x01);
            CHECK(bkPayload[3 + 0x5F] == 'R');
            CHECK(bkPayload[3 + 0x60] == 'o');
            CHECK(bkPayload[3 + 0x61] == 'u');
        }

        auto shine = Shine::Protocol::Shine2005::ConvertAvatarListFromTW2012(payload);
        CHECK(shine.ok());
        if (shine.ok()) {
            const auto& shinePayload = shine.value();
            CHECK(shinePayload.size() == 94);
            CHECK(shinePayload[0] == 0x00);
            CHECK(shinePayload[1] == 0x00);
            CHECK(shinePayload[2] == 0x01);
            CHECK(shinePayload[3 + 0x14] == 0x01);
            CHECK(shinePayload[3 + 0x15] == 0x00);
            CHECK(shinePayload[3 + 0x16] == 0x00);
            CHECK(shinePayload[3 + 0x17] == 'R');
            CHECK(shinePayload[3 + 0x18] == 'o');
            CHECK(shinePayload[3 + 0x19] == 'u');
            CHECK(shinePayload[3 + 0x28] == 0x41);
            CHECK(shinePayload[3 + 0x29] == 0x00);
            CHECK(shinePayload[3 + 0x2A] == 0x00);
            CHECK(shinePayload[3 + 0x2B] == 0x01);
            CHECK(shinePayload.size() == 3 + Shine::Protocol::Shine2005::kAvatarRecordSize);
        }
    }

    // Existing roster characters may have an advanced/non-creation class.
    // The roster wire field is five bits wide and must not reuse the stricter
    // client-create class whitelist.
    AvatarInformation advanced = avatar;
    advanced.charNo = 1235;
    advanced.name = "Advanced";
    advanced.classId = 2;
    std::vector<AvatarInformation> advancedRoster{advanced};
    auto advancedList = EncodeAvatarList(0, advancedRoster);
    CHECK(advancedList.ok());
    if (advancedList.ok()) {
        CHECK(advancedList.value().size() == 128);
        CHECK((advancedList.value()[47] & 0x7CU) == (2U << 2U));
    }

    // Incoming character creation remains restricted to creation classes.
    auto invalidCreateClass = stormy;
    invalidCreateClass[17] = static_cast<Byte>((1U & 0x03U) | (2U << 2U));
    CHECK(!ParseAvatarCreateRequest(invalidCreateClass).ok());

    std::vector<AvatarInformation> fiveAvatars(5, avatar);
    auto fiveAvatarList = EncodeAvatarList(0, fiveAvatars);
    CHECK(fiveAvatarList.ok());
    if (fiveAvatarList.ok()) {
        CHECK(!Shine::Protocol::BK2006::ConvertAvatarListFromTW2012(fiveAvatarList.value()).ok());
        CHECK(!Shine::Protocol::Shine2005::ConvertAvatarListFromTW2012(fiveAvatarList.value()).ok());
    }

    AvatarInformation longName = avatar;
    longName.name = "12345678901234567";
    std::vector<AvatarInformation> longNameRoster{longName};
    auto longNameList = EncodeAvatarList(0, longNameRoster);
    CHECK(longNameList.ok());
    if (longNameList.ok()) {
        CHECK(!Shine::Protocol::BK2006::ConvertAvatarListFromTW2012(longNameList.value()).ok());
        CHECK(!Shine::Protocol::Shine2005::ConvertAvatarListFromTW2012(longNameList.value()).ok());
    }

    std::vector<AvatarInformation> tooMany(6, avatar);
    CHECK(!EncodeAvatarList(0, tooMany).ok());

    return FinishTests("TW2012AvatarPacketTests");
}
