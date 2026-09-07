#include "TestSupport.h"
#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "TW2012/WorldManager/CharacterLoginBridge.h"

#include <array>
#include <vector>

int main() {
    using namespace Shine;
    using namespace Shine::Protocol::TW2012;
    using namespace Shine::TW2012::WorldManager;

    AvatarInformation stormy;
    stormy.charNo = 15;
    stormy.name = "Stormy";
    stormy.level = 21;
    stormy.slot = 0;
    stormy.map = "Eld";
    stormy.loginZone = "Eld";
    stormy.race = 1;
    stormy.classId = 4;
    stormy.gender = 0;
    stormy.hair = 25;
    stormy.hairColor = 1;
    stormy.face = 1;

    AvatarInformation lizzie = stormy;
    lizzie.charNo = 18;
    lizzie.name = "LizzieBorden";
    lizzie.level = 126;
    lizzie.slot = 2;
    lizzie.map = "Adl";
    lizzie.loginZone = "Adl";
    lizzie.classId = 16;

    std::vector<AvatarInformation> avatars{stormy, lizzie};
    auto roster = EncodeAvatarList(0, avatars);
    CHECK(roster.ok());
    if (!roster.ok()) return FinishTests("TW2012CharacterLoginBridgeTests");

    auto selected = BuildCharacterLoginResponse(
        roster.value(), ByteVector{0x02}, "127.0.0.1", 9120);
    CHECK(selected.ok());
    if (selected.ok()) {
        CHECK(selected.value().slot == 2);
        CHECK(selected.value().charNo.has_value());
        CHECK(selected.value().charNo.value_or(0) == 18);
        CHECK(selected.value().characterId.has_value());
        if (selected.value().characterId) {
            std::array<Byte, 16> expected{};
            const std::string name = "LizzieBorden";
            for (std::size_t i = 0; i < name.size(); ++i) expected[i] = static_cast<Byte>(name[i]);
            CHECK(*selected.value().characterId == expected);
        }
        CHECK(selected.value().response.opcode == kCharacterLoginAck.wire);
        CHECK(selected.value().response.payload.size() == 18);

        CHECK(selected.value().postAckFrames.size() == 3);
        if (selected.value().postAckFrames.size() == 3) {
            const auto& shortcut = selected.value().postAckFrames[0];
            const auto& keymap = selected.value().postAckFrames[1];
            const auto& gameOption = selected.value().postAckFrames[2];

            CHECK(shortcut.opcode == 0x7032);
            CHECK(shortcut.payload.size() == 44);
            CHECK(shortcut.payload.front() == 0x06);
            CHECK(shortcut.payload.back() == 0x00);

            CHECK(keymap.opcode == 0x7033);
            CHECK(keymap.payload.size() == 382);
            CHECK(keymap.payload[0] == 0x5F);
            CHECK(keymap.payload[1] == 0x00);
            CHECK(keymap.payload[2] == 0x00);
            CHECK(keymap.payload[3] == 0x00);
            CHECK(keymap.payload[keymap.payload.size() - 4] == 0x5E);
            CHECK(keymap.payload[keymap.payload.size() - 3] == 0x00);
            CHECK(keymap.payload[keymap.payload.size() - 2] == 0x00);
            CHECK(keymap.payload[keymap.payload.size() - 1] == 0x00);

            CHECK(gameOption.opcode == 0x7034);
            CHECK(gameOption.payload.size() == 74);
            CHECK(gameOption.payload[0] == 0x18);
            CHECK(gameOption.payload[1] == 0x00);
        }
    }

    auto emptySlot = BuildCharacterLoginResponse(
        roster.value(), ByteVector{0x01}, "127.0.0.1", 9120);
    CHECK(emptySlot.ok());
    if (emptySlot.ok()) {
        CHECK(!emptySlot.value().charNo.has_value());
        CHECK(!emptySlot.value().characterId.has_value());
        CHECK(emptySlot.value().response.opcode == kCharacterLoginFailAck.wire);
        CHECK(emptySlot.value().response.payload == ByteVector({0x44,0x01}));
        CHECK(emptySlot.value().postAckFrames.empty());
    }

    auto invalidSlot = BuildCharacterLoginResponse(
        roster.value(), ByteVector{0x05}, "127.0.0.1", 9120);
    CHECK(invalidSlot.ok());
    if (invalidSlot.ok()) {
        CHECK(!invalidSlot.value().characterId.has_value());
        CHECK(invalidSlot.value().response.opcode == kCharacterLoginFailAck.wire);
        CHECK(invalidSlot.value().response.payload == ByteVector({0x43,0x01}));
        CHECK(invalidSlot.value().postAckFrames.empty());
    }

    CHECK(!BuildCharacterLoginResponse(
        roster.value(), ByteVector{}, "127.0.0.1", 9120).ok());

    return FinishTests("TW2012CharacterLoginBridgeTests");
}
