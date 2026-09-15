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

Result<std::optional<Protocol::Frame>> BuildRetailPostHandoffResponse(
    std::uint16_t requestOpcode,
    ByteView requestPayload) {
    using namespace Protocol::TW2012;

    const auto requireEmpty = [&]() -> Result<std::optional<Protocol::Frame>> {
        if (!requestPayload.empty()) {
            return Result<std::optional<Protocol::Frame>>::Failure(
                "TW2012 retail post-handoff request expected empty payload");
        }
        return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
    };

    if (requestOpcode == kCharacterOptionShortcutDataRequest.wire ||
        requestOpcode == kCharacterOptionGameRequest.wire ||
        requestOpcode == kCharacterOptionKeyMappingRequest.wire) {
        auto validated = requireEmpty();
        if (!validated.ok()) return validated;

        // The base-engine option gate waits for all five GET replies. Older
        // Bright Kingdom response handlers set their readiness flag first and
        // accept status byte 0 as "no persisted data". Historical runtime
        // captures also show these three ACKs as a single zero byte.
        const auto responseOpcode =
            requestOpcode == kCharacterOptionShortcutDataRequest.wire
                ? kCharacterOptionShortcutDataAck.wire
                : requestOpcode == kCharacterOptionGameRequest.wire
                    ? kCharacterOptionGameAck.wire
                    : kCharacterOptionKeyMappingAck.wire;
        return Result<std::optional<Protocol::Frame>>::Success(Protocol::Frame{
            responseOpcode,
            ByteVector{0x00},
        });
    }

    if (requestOpcode == kCharacterOptionShortcutSizeRequest.wire) {
        auto validated = requireEmpty();
        if (!validated.ok()) return validated;

        // Successful TW2012 retail WM capture. This is the client-side
        // option-size response requested after 0x1003 and before map commit.
        static constexpr std::string_view kPayload =
            "0030000000309b451cf4342b0a44a31443ccfffd1b2cc04300";
        return Result<std::optional<Protocol::Frame>>::Success(Protocol::Frame{
            kCharacterOptionShortcutSizeAck.wire,
            DecodeOracleHex(kPayload),
        });
    }

    if (requestOpcode == kCharacterOptionWindowPositionRequest.wire) {
        auto validated = requireEmpty();
        if (!validated.ok()) return validated;

        // Successful TW2012 retail WM capture. The payload contains opaque
        // legacy option/window state; preserve it byte-for-byte for this
        // boundary probe rather than inventing a structure prematurely.
        static constexpr std::string_view kPayload =
            "00289b611e0000611e7f0000007f000000c000611e02000000000000003d08003550645b6e00000000080000007f000000fdffffff900600967f00000050645b6eb8fb381e000000003d080035c000611e580600003d0800005afeffffa853611e0000611e0a00000001000000000100016304000070a6611e0000611e7f00000070a6611e78a6611e00000000a853611e7f000000fc01000000000000010000002800011e7002611eff0700003d08003500000000630400007002611e77a6611e7f00000000000000fcfc381e70b50e77f29f9cc2feffffff98fc381e1c710b774c060000580600000000000068fc381e309b611e0000611ec0fc0101a853611ec000611e3d08003597060000200000000000750f0000ab00fc0100007002611e200000004b001b00f0fc381e44b37b18e8fc381e5f650b775300000020000000bca7750f0000ab00feffffffd4fc381e080000004c0600000200000078a6611e30000000d007fc0064000000442d966e30000000309b611e709d781830b37b18000000002cc04300";
        return Result<std::optional<Protocol::Frame>>::Success(Protocol::Frame{
            kCharacterOptionWindowPositionAck.wire,
            DecodeOracleHex(kPayload),
        });
    }

    if (requestOpcode == kPostHandoffAuxRequest.wire) {
        auto validated = requireEmpty();
        if (!validated.ok()) return validated;

        return Result<std::optional<Protocol::Frame>>::Success(Protocol::Frame{
            kPostHandoffAuxAck.wire,
            ByteVector{0xB1, 0x0D, 0x00, 0x00},
        });
    }

    return Result<std::optional<Protocol::Frame>>::Success(std::nullopt);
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
