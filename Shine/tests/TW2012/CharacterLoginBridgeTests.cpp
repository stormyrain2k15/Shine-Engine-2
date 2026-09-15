#include "TestSupport.h"
#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "TW2012/WorldManager/CharacterLoginBridge.h"

#include <array>
#include <string_view>
#include <vector>

namespace {

Shine::Byte HexNibble(char value) {
    if (value >= '0' && value <= '9') return static_cast<Shine::Byte>(value - '0');
    if (value >= 'a' && value <= 'f') return static_cast<Shine::Byte>(value - 'a' + 10);
    if (value >= 'A' && value <= 'F') return static_cast<Shine::Byte>(value - 'A' + 10);
    return 0;
}

Shine::ByteVector DecodeHex(std::string_view text) {
    Shine::ByteVector out;
    out.reserve(text.size() / 2);
    for (std::size_t i = 0; i + 1 < text.size(); i += 2) {
        out.push_back(static_cast<Shine::Byte>((HexNibble(text[i]) << 4U) | HexNibble(text[i + 1])));
    }
    return out;
}

}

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

    const auto shortcutSizeReply = BuildRetailPostHandoffResponse(0x7004, {});
    CHECK(shortcutSizeReply.ok());
    CHECK(shortcutSizeReply.ok() && shortcutSizeReply.value().has_value());
    if (shortcutSizeReply.ok() && shortcutSizeReply.value()) {
        CHECK(shortcutSizeReply.value()->opcode == 0x7005);
        CHECK(shortcutSizeReply.value()->payload == DecodeHex(
            "0030000000309b451cf4342b0a44a31443ccfffd1b2cc04300"));
    }

    const auto windowPositionReply = BuildRetailPostHandoffResponse(0x700C, {});
    CHECK(windowPositionReply.ok());
    CHECK(windowPositionReply.ok() && windowPositionReply.value().has_value());
    if (windowPositionReply.ok() && windowPositionReply.value()) {
        CHECK(windowPositionReply.value()->opcode == 0x700D);
        CHECK(windowPositionReply.value()->payload == DecodeHex(
            "00289b611e0000611e7f0000007f000000c000611e02000000000000003d08003550645b6e00000000080000007f000000fdffffff900600967f00000050645b6eb8fb381e000000003d080035c000611e580600003d0800005afeffffa853611e0000611e0a00000001000000000100016304000070a6611e0000611e7f00000070a6611e78a6611e00000000a853611e7f000000fc01000000000000010000002800011e7002611eff0700003d08003500000000630400007002611e77a6611e7f00000000000000fcfc381e70b50e77f29f9cc2feffffff98fc381e1c710b774c060000580600000000000068fc381e309b611e0000611ec0fc0101a853611ec000611e3d08003597060000200000000000750f0000ab00fc0100007002611e200000004b001b00f0fc381e44b37b18e8fc381e5f650b775300000020000000bca7750f0000ab00feffffffd4fc381e080000004c0600000200000078a6611e30000000d007fc0064000000442d966e30000000309b611e709d781830b37b18000000002cc04300"));
    }

    const std::array<std::pair<std::uint16_t, std::uint16_t>, 3> bkOptionGatePairs{{
        {0x7002, 0x7003},
        {0x700A, 0x700B},
        {0x700E, 0x700F},
    }};
    for (const auto& [request, ack] : bkOptionGatePairs) {
        const auto reply = BuildRetailPostHandoffResponse(request, {});
        CHECK(reply.ok());
        CHECK(reply.ok() && reply.value().has_value());
        if (reply.ok() && reply.value()) {
            CHECK(reply.value()->opcode == ack);
            CHECK(reply.value()->payload == ByteVector({0x00}));
        }
        CHECK(!BuildRetailPostHandoffResponse(request, ByteVector{0x01}).ok());
    }

    const auto auxReply = BuildRetailPostHandoffResponse(0x7C06, {});
    CHECK(auxReply.ok());
    CHECK(auxReply.ok() && auxReply.value().has_value());
    if (auxReply.ok() && auxReply.value()) {
        CHECK(auxReply.value()->opcode == 0x7C07);
        CHECK(auxReply.value()->payload == ByteVector({0xB1, 0x0D, 0x00, 0x00}));
    }

    const auto unknownReply = BuildRetailPostHandoffResponse(0x2222, {});
    CHECK(unknownReply.ok());
    CHECK(unknownReply.ok() && !unknownReply.value().has_value());

    CHECK(!BuildRetailPostHandoffResponse(0x7004, ByteVector{0x01}).ok());
    CHECK(!BuildRetailPostHandoffResponse(0x700C, ByteVector{0x01}).ok());
    CHECK(!BuildRetailPostHandoffResponse(0x7C06, ByteVector{0x01}).ok());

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
