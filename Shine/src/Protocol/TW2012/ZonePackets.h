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

// Exact client-request layouts recovered from the 2026-09-08 TW2012 retail
// long-run capture. Cell values are intentionally kept as opaque packed u16s
// until the inventory/storage address bit layout is proven independently.
struct ItemBuyRequest {
    std::uint16_t itemId{};
    std::uint32_t quantity{};
};

struct ItemPickRequest {
    std::uint16_t groundHandle{};
};

struct ItemRelocateRequest {
    std::uint16_t sourceCell{};
    std::uint16_t destinationCell{};
};

struct ItemEquipRequest {
    std::uint8_t slot{};
};

struct ItemUseRequest {
    std::uint16_t cell{};
};

struct SkillObjectCastRequest {
    std::uint16_t skillId{};
    std::uint16_t targetHandle{};
};

struct SkillFieldCastRequest {
    std::uint16_t skillId{};
    std::uint32_t x{};
    std::uint32_t y{};
};

// Retail ABSTATE_INFORMATION is three packed dwords. The state index is kept
// numeric at this protocol boundary so data sets with newer TW-only states
// (for example captured state 0x0248) do not require guessed names.
struct AbStateInformation {
    std::uint32_t stateId{};
    std::uint32_t remainingMillis{};
    std::uint32_t strength{};
};

// NC_AUCTION_REGISTER_GOOD_REQ is 13 packed bytes in TW2012. The captured
// transaction is consistent with slot + quantity + 64-bit price and the
// server immediately removes the registered inventory cell before ACKing.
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

[[nodiscard]] Frame BuildBattleAbStateSetFrame(
    std::uint16_t handle,
    std::uint32_t stateId);
[[nodiscard]] Frame BuildBattleAbStateResetFrame(
    std::uint16_t handle,
    std::uint32_t stateId);
[[nodiscard]] Frame BuildBattleAbStateInformFrame(
    std::uint32_t stateId,
    std::uint32_t keepMillis);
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

// Successful TW2012 retail Zone startup sends 0x180F NC_MAP_REGIST_CMD on each
// authenticated WorldManager S2S channel. This is the exact 86-record map
// advertisement observed in the Sweet Alliance runtime oracle; it includes RouN.
[[nodiscard]] Frame BuildRetailZoneMapRegistrationFrame();

// Diagnostic TW2012 retail-oracle fanout observed immediately before 0x1802.
// BASE/SHAPE and registration-number fields are dynamic. The remaining starter
// state is the captured Aqua level-1 baseline until the full Character->WM->Zone
// state stream is reconstructed.
[[nodiscard]] std::vector<Frame> BuildRetailMapLoginBootstrapFrames(
    const CharacterBaseData& base,
    const CharacterShapeData& shape);

}
