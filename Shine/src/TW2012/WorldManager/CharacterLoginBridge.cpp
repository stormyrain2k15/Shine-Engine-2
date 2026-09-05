#include "TW2012/WorldManager/CharacterLoginBridge.h"

#include "Protocol/TW2012/CharacterLoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/S2SPackets.h"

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
        return Result<CharacterLoginBridgeResult>::Success(std::move(result));
    }

    result.response = Protocol::Frame{
        kCharacterLoginFailAck.wire,
        EncodeCharacterLoginFailure(0x0144),
    };
    return Result<CharacterLoginBridgeResult>::Success(std::move(result));
}

}
