#include "TW2012/WorldManager/CharacterLoginBridge.h"

#include "Protocol/TW2012/CharacterLoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/S2SPackets.h"

#include <string_view>
#include <utility>

namespace Shine::TW2012::WorldManager {
namespace {
constexpr std::size_t kRosterHeaderSize = 3;
constexpr std::size_t kAvatarNameOffset = 0x04;
constexpr std::size_t kAvatarSlotOffset = 0x1A;

std::int32_t ReadI32LE(ByteView bytes, std::size_t offset) {
    const auto value = static_cast<std::uint32_t>(bytes[offset]) |
        (static_cast<std::uint32_t>(bytes[offset + 1]) << 8U) |
        (static_cast<std::uint32_t>(bytes[offset + 2]) << 16U) |
        (static_cast<std::uint32_t>(bytes[offset + 3]) << 24U);
    return static_cast<std::int32_t>(value);
}

Byte HexNibble(char value) {
    if (value >= '0' && value <= '9') return static_cast<Byte>(value - '0');
    if (value >= 'a' && value <= 'f') return static_cast<Byte>(value - 'a' + 10);
    if (value >= 'A' && value <= 'F') return static_cast<Byte>(value - 'A' + 10);
    return 0;
}

ByteVector DecodeOracleHex(std::string_view text) {
    ByteVector out;
    out.reserve(text.size() / 2);
    for (std::size_t i = 0; i + 1 < text.size(); i += 2) {
        out.push_back(static_cast<Byte>((HexNibble(text[i]) << 4U) | HexNibble(text[i + 1])));
    }
    return out;
}

std::vector<Protocol::Frame> BuildRetailCharOptionBootstrap() {
    using namespace Protocol::TW2012;

    // Successful TW2012 retail WM capture, emitted immediately after 0x1003.
    // These are a boundary oracle for the base-engine handoff; DB-backed option
    // persistence remains a later reconstruction step.
    static constexpr std::string_view kShortcut =
        "06000004000000000001040001000000020300b80b0000030300cc0b00000a0100ac0d00000b0100b10d0000";
    static constexpr std::string_view kKeymap =
        "5f00000000790100001b0200004303000056040000490500004b0600004c070000480800006f090000de0a00004d0b0000550c0000500d0000000e0000460f000047100000001100000012000000130000001400000d1500124e160012471700000018001250190000001a0000001b0000571c0000581d0000531e0000411f000044200000202100005a22000026230000282400002525000027260000002700000028000024290000542a0000f52b0000422c00105a2d0000002e0000232f000031300000323100003332000034330000353400003635000037360000383700003938000030390000bd3a0000bb3b0010313c0010323d0010333e0010343f0010354000103641001037420010384300103944001030450010bd460010bb4700123148001232490012334a0012344b0012354c0012364d0012374e0012384f00123950001230510012bd520012bb530000005400000055000000560000005700000058000000590000005a0000005b0000005c0000005d0000005e000000";
    static constexpr std::string_view kGameOption =
        "18000000010100010200010300010400000500010600000700010800010900010a00010b00010c00000d00000e00000f0000100001110000120000130000140001150000160000170000";

    std::vector<Protocol::Frame> frames;
    frames.reserve(3);
    frames.push_back(Protocol::Frame{
        kCharacterOptionImproveGetShortcutData.wire,
        DecodeOracleHex(kShortcut),
    });
    frames.push_back(Protocol::Frame{
        kCharacterOptionImproveGetKeymap.wire,
        DecodeOracleHex(kKeymap),
    });
    frames.push_back(Protocol::Frame{
        kCharacterOptionImproveGetGameOption.wire,
        DecodeOracleHex(kGameOption),
    });
    return frames;
}
}

Result<CharacterLoginBridgeResult> BuildCharacterLoginResponse(
    ByteView rosterPayload,
    ByteView requestPayload,
    const std::string& zoneIp,
    std::uint16_t zonePort) {
    using namespace Protocol::TW2012;

    auto request = ParseCharacterLoginRequest(requestPayload);
    if (!request.ok()) {
        return Result<CharacterLoginBridgeResult>::Failure(request.error());
    }

    CharacterLoginBridgeResult result;
    result.slot = request.value().slot;

    if (result.slot >= kMaximumAvatarCount) {
        result.response = Protocol::Frame{
            kCharacterLoginFailAck.wire,
            EncodeCharacterLoginFailure(0x0143),
        };
        return Result<CharacterLoginBridgeResult>::Success(std::move(result));
    }

    auto roster = ValidateAvatarInfoResponse(rosterPayload);
    if (!roster.ok()) {
        return Result<CharacterLoginBridgeResult>::Failure(roster.error());
    }
    if (roster.value().backendFailure) {
        return Result<CharacterLoginBridgeResult>::Failure(
            "TW2012 character login cannot use failed avatar roster");
    }

    for (std::size_t index = 0; index < roster.value().avatarCount; ++index) {
        const std::size_t record = kRosterHeaderSize + index * kAvatarInformationRecordSize;
        if (rosterPayload[record + kAvatarSlotOffset] != result.slot) continue;

        const auto charNo = ReadI32LE(rosterPayload, record);
        if (charNo <= 0) break;
        result.charNo = charNo;

        std::array<Byte, 16> characterId{};
        for (std::size_t i = 0; i < characterId.size(); ++i) {
            characterId[i] = rosterPayload[record + kAvatarNameOffset + i];
        }
        result.characterId = characterId;

        auto ack = EncodeCharacterLoginAck(zoneIp, zonePort);
        if (!ack.ok()) {
            return Result<CharacterLoginBridgeResult>::Failure(ack.error());
        }
        result.response = Protocol::Frame{kCharacterLoginAck.wire, std::move(ack).value()};
        result.postAckFrames = BuildRetailCharOptionBootstrap();
        return Result<CharacterLoginBridgeResult>::Success(std::move(result));
    }

    result.response = Protocol::Frame{
        kCharacterLoginFailAck.wire,
        EncodeCharacterLoginFailure(0x0144),
    };
    return Result<CharacterLoginBridgeResult>::Success(std::move(result));
}

}
