#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/CharacterDataPackets.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace Shine::Protocol::TW2012 {

inline constexpr std::size_t kMapLoginWorldManagerHandleOffset = 0;
inline constexpr std::size_t kMapLoginCharacterIdOffset = 2;
inline constexpr std::size_t kMapLoginCharacterIdSize = 16;
inline constexpr std::size_t kMapLoginChecksumOffset = 18;
inline constexpr std::size_t kMapLoginChecksumSize = 960;
inline constexpr std::size_t kMapLoginRequestPayloadSize = 978;
inline constexpr std::size_t kMapLoginAckCharacterHandleOffset = 0;
inline constexpr std::size_t kMapLoginAckParameterOffset = 2;
inline constexpr std::size_t kMapLoginAckParameterSize = 228;
inline constexpr std::size_t kMapLoginAckCoordinateOffset = 230;
inline constexpr std::size_t kMapLoginAckPayloadSize = 238;
inline constexpr std::size_t kRetailMapRegistrationRecordSize = 15;
inline constexpr std::size_t kRetailMapRegistrationRecordCount = 86;
inline constexpr std::size_t kRetailMapRegistrationPayloadSize =
    2 + kRetailMapRegistrationRecordCount * kRetailMapRegistrationRecordSize;

struct MapLoginRequest {
    std::uint16_t worldManagerHandle{};
    std::array<Byte, kMapLoginCharacterIdSize> characterId{};
    std::string characterIdText;
    ByteVector checksum;
};

struct MapLoginAck {
    std::uint16_t characterHandle{};
    std::array<Byte, kMapLoginAckParameterSize> parameterData{};
    std::uint32_t x{};
    std::uint32_t y{};
};

struct ItemBuyRequest {
    std::uint16_t itemId{};
    std::uint32_t quantity{};
};
struct ItemPickRequest { std::uint16_t groundHandle{}; };
struct ItemRelocateRequest {
    std::uint16_t sourceCell{};
    std::uint16_t destinationCell{};
};
struct ItemEquipRequest { std::uint8_t slot{}; };
struct ItemUseRequest { std::uint16_t cell{}; };
struct SkillObjectCastRequest {
    std::uint16_t skillId{};
    std::uint16_t targetHandle{};
};
struct SkillFieldCastRequest {
    std::uint16_t skillId{};
    std::uint32_t x{};
    std::uint32_t y{};
};
struct AbStateInformation {
    std::uint32_t stateId{};
    std::uint32_t remainingMillis{};
    std::uint32_t strength{};
};
struct AuctionRegisterGoodRequest {
    std::uint8_t inventorySlot{};
    std::uint32_t quantity{};
    std::uint64_t price{};
};

[[nodiscard]] Result<bool> ValidateZoneSeedRequest(ByteView payload);
[[nodiscard]] Result<ByteVector> EncodeZoneSeedAck(std::uint16_t xorPosition);
[[nodiscard]] Result<MapLoginRequest> ParseMapLoginRequest(ByteView payload);
[[nodiscard]] ByteVector EncodeMapLoginAck(const MapLoginAck& ack);

[[nodiscard]] Result<ItemBuyRequest> ParseItemBuyRequest(ByteView payload);
[[nodiscard]] Result<ItemPickRequest> ParseItemPickRequest(ByteView payload);
[[nodiscard]] Result<ItemRelocateRequest> ParseItemRelocateRequest(ByteView payload);
[[nodiscard]] Result<ItemEquipRequest> ParseItemEquipRequest(ByteView payload);
[[nodiscard]] Result<ItemUseRequest> ParseItemUseRequest(ByteView payload);
[[nodiscard]] Result<SkillObjectCastRequest> ParseSkillObjectCastRequest(ByteView payload);
[[nodiscard]] Result<SkillFieldCastRequest> ParseSkillFieldCastRequest(ByteView payload);
[[nodiscard]] Result<AuctionRegisterGoodRequest> ParseAuctionRegisterGoodRequest(ByteView payload);

// Exact TW retail post-commit sequence for a successful 0x300B relocation:
// 0x3001 clears source, 0x3001 paints destination with itemId + raw attribute
// bytes, then 0x300C carries the captured success marker 0x0241.
[[nodiscard]] Result<std::array<Frame, 3>> BuildItemRelocateClientCommitFrames(
    std::uint16_t sourceCell,
    std::uint16_t destinationCell,
    std::uint16_t itemId,
    ByteView rawAttributes);

[[nodiscard]] Frame BuildBattleAbStateSetFrame(std::uint16_t handle, std::uint32_t stateId);
[[nodiscard]] Frame BuildBattleAbStateResetFrame(std::uint16_t handle, std::uint32_t stateId);
[[nodiscard]] Frame BuildBattleAbStateInformFrame(std::uint32_t stateId, std::uint32_t keepMillis);
[[nodiscard]] Frame BuildBriefInfoAbStateChangeFrame(
    std::uint16_t handle,
    const AbStateInformation& info);
[[nodiscard]] Result<Frame> BuildBriefInfoAbStateChangeListFrame(
    std::uint16_t handle,
    std::span<const AbStateInformation> infos);
[[nodiscard]] Frame BuildSkillCastSuccessAck();
[[nodiscard]] Frame BuildSkillObjectHitStartFrame(
    std::uint16_t skillId,
    std::uint16_t targetHandle,
    std::uint16_t attackSequence);
[[nodiscard]] Frame BuildSkillFieldHitStartFrame(
    std::uint16_t skillId,
    std::uint32_t x,
    std::uint32_t y,
    std::uint16_t attackSequence);
[[nodiscard]] Frame BuildSkillCooldownFrame(
    std::uint16_t skillId,
    std::uint32_t cooldownValue);
[[nodiscard]] Frame BuildRetailZoneMapRegistrationFrame();
[[nodiscard]] std::vector<Frame> BuildRetailMapLoginBootstrapFrames(
    const CharacterBaseData& base,
    const CharacterShapeData& shape);

}
