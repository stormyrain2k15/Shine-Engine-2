#include "Protocol/TW2012/ZonePackets.h"

#include "Protocol/TW2012/Opcodes.h"

namespace Shine::Protocol::TW2012 {
namespace {

std::uint16_t ReadU16(ByteView bytes, std::size_t offset) {
    return static_cast<std::uint16_t>(bytes[offset]) |
        (static_cast<std::uint16_t>(bytes[offset + 1U]) << 8U);
}

std::uint32_t ReadU32(ByteView bytes, std::size_t offset) {
    return static_cast<std::uint32_t>(bytes[offset]) |
        (static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U) |
        (static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U) |
        (static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U);
}

std::uint64_t ReadU64(ByteView bytes, std::size_t offset) {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < 8U; ++i) {
        value |= static_cast<std::uint64_t>(bytes[offset + i]) << (8U * i);
    }
    return value;
}

void AppendU16(ByteVector& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<Byte>(value & 0xFFU));
    bytes.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
}

void AppendU32(ByteVector& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<Byte>(value & 0xFFU));
    bytes.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
    bytes.push_back(static_cast<Byte>((value >> 16U) & 0xFFU));
    bytes.push_back(static_cast<Byte>((value >> 24U) & 0xFFU));
}

void AppendAbStateInformation(ByteVector& bytes, const AbStateInformation& info) {
    AppendU32(bytes, info.stateId);
    AppendU32(bytes, info.remainingMillis);
    AppendU32(bytes, info.strength);
}

template <typename T>
Result<T> WrongSize(const char* packetName, std::size_t expected) {
    return Result<T>::Failure(
        std::string("TW2012 ") + packetName + " payload must be exactly " +
        std::to_string(expected) + " bytes");
}

}

Result<ItemBuyRequest> ParseItemBuyRequest(ByteView payload) {
    if (payload.size() != 6U) return WrongSize<ItemBuyRequest>("ITEM_BUY_REQ", 6U);
    return Result<ItemBuyRequest>::Success(ItemBuyRequest{
        ReadU16(payload, 0U),
        ReadU32(payload, 2U),
    });
}

Result<ItemPickRequest> ParseItemPickRequest(ByteView payload) {
    if (payload.size() != 2U) return WrongSize<ItemPickRequest>("ITEM_PICK_REQ", 2U);
    return Result<ItemPickRequest>::Success(ItemPickRequest{ReadU16(payload, 0U)});
}

Result<ItemRelocateRequest> ParseItemRelocateRequest(ByteView payload) {
    if (payload.size() != 4U) return WrongSize<ItemRelocateRequest>("ITEM_RELOC_REQ", 4U);
    return Result<ItemRelocateRequest>::Success(ItemRelocateRequest{
        ReadU16(payload, 0U),
        ReadU16(payload, 2U),
    });
}

Result<ItemEquipRequest> ParseItemEquipRequest(ByteView payload) {
    if (payload.size() != 1U) return WrongSize<ItemEquipRequest>("ITEM_EQUIP_REQ", 1U);
    return Result<ItemEquipRequest>::Success(ItemEquipRequest{payload[0]});
}

Result<ItemUseRequest> ParseItemUseRequest(ByteView payload) {
    if (payload.size() != 2U) return WrongSize<ItemUseRequest>("ITEM_USE_REQ", 2U);
    return Result<ItemUseRequest>::Success(ItemUseRequest{ReadU16(payload, 0U)});
}

Result<SkillObjectCastRequest> ParseSkillObjectCastRequest(ByteView payload) {
    if (payload.size() != 4U) {
        return WrongSize<SkillObjectCastRequest>("BAT_SKILLBASH_OBJ_CAST_REQ", 4U);
    }
    return Result<SkillObjectCastRequest>::Success(SkillObjectCastRequest{
        ReadU16(payload, 0U),
        ReadU16(payload, 2U),
    });
}

Result<SkillFieldCastRequest> ParseSkillFieldCastRequest(ByteView payload) {
    if (payload.size() != 10U) {
        return WrongSize<SkillFieldCastRequest>("BAT_SKILLBASH_FLD_CAST_REQ", 10U);
    }
    return Result<SkillFieldCastRequest>::Success(SkillFieldCastRequest{
        ReadU16(payload, 0U),
        ReadU32(payload, 2U),
        ReadU32(payload, 6U),
    });
}

Result<AuctionRegisterGoodRequest> ParseAuctionRegisterGoodRequest(ByteView payload) {
    if (payload.size() != 13U) {
        return WrongSize<AuctionRegisterGoodRequest>("AUCTION_REGISTER_GOOD_REQ", 13U);
    }
    return Result<AuctionRegisterGoodRequest>::Success(AuctionRegisterGoodRequest{
        payload[0],
        ReadU32(payload, 1U),
        ReadU64(payload, 5U),
    });
}

Result<std::array<Frame, 3>> BuildItemRelocateClientCommitFrames(
    std::uint16_t sourceCell,
    std::uint16_t destinationCell,
    std::uint16_t itemId,
    ByteView rawAttributes) {
    if (sourceCell == destinationCell) {
        return Result<std::array<Frame, 3>>::Failure(
            "TW2012 item relocation source and destination cells must differ");
    }

    ByteVector clearSource;
    clearSource.reserve(6U);
    AppendU16(clearSource, destinationCell);
    AppendU16(clearSource, sourceCell);
    AppendU16(clearSource, 0xFFFFU);

    ByteVector paintDestination;
    paintDestination.reserve(6U + rawAttributes.size());
    AppendU16(paintDestination, sourceCell);
    AppendU16(paintDestination, destinationCell);
    AppendU16(paintDestination, itemId);
    paintDestination.insert(
        paintDestination.end(), rawAttributes.begin(), rawAttributes.end());

    std::array<Frame, 3> frames{
        Frame{kItemCellChange.wire, std::move(clearSource)},
        Frame{kItemCellChange.wire, std::move(paintDestination)},
        Frame{kItemRelocateAck.wire, ByteVector{0x41U, 0x02U}},
    };
    return Result<std::array<Frame, 3>>::Success(std::move(frames));
}

Frame BuildBattleAbStateSetFrame(std::uint16_t handle, std::uint32_t stateId) {
    ByteVector payload;
    payload.reserve(6U);
    AppendU16(payload, handle);
    AppendU32(payload, stateId);
    return Frame{kBattleAbStateSet.wire, std::move(payload)};
}

Frame BuildBattleAbStateResetFrame(std::uint16_t handle, std::uint32_t stateId) {
    ByteVector payload;
    payload.reserve(6U);
    AppendU16(payload, handle);
    AppendU32(payload, stateId);
    return Frame{kBattleAbStateReset.wire, std::move(payload)};
}

Frame BuildBattleAbStateInformFrame(std::uint32_t stateId, std::uint32_t keepMillis) {
    ByteVector payload;
    payload.reserve(8U);
    AppendU32(payload, stateId);
    AppendU32(payload, keepMillis);
    return Frame{kBattleAbStateInform.wire, std::move(payload)};
}

Frame BuildBriefInfoAbStateChangeFrame(
    std::uint16_t handle,
    const AbStateInformation& info) {
    ByteVector payload;
    payload.reserve(14U);
    AppendU16(payload, handle);
    AppendAbStateInformation(payload, info);
    return Frame{kBriefInfoAbStateChange.wire, std::move(payload)};
}

Result<Frame> BuildBriefInfoAbStateChangeListFrame(
    std::uint16_t handle,
    std::span<const AbStateInformation> infos) {
    if (infos.size() > 0xFFU) {
        return Result<Frame>::Failure(
            "TW2012 BRIEFINFO_ABSTATE_CHANGE_LIST count exceeds packed u8 capacity");
    }

    ByteVector payload;
    payload.reserve(3U + infos.size() * 12U);
    AppendU16(payload, handle);
    payload.push_back(static_cast<Byte>(infos.size()));
    for (const auto& info : infos) AppendAbStateInformation(payload, info);
    return Result<Frame>::Success(
        Frame{kBriefInfoAbStateChangeList.wire, std::move(payload)});
}

Frame BuildSkillCastSuccessAck() {
    return Frame{kBattleSkillCastSuccessAck.wire, {}};
}

Frame BuildSkillObjectHitStartFrame(
    std::uint16_t skillId,
    std::uint16_t targetHandle,
    std::uint16_t attackSequence) {
    ByteVector payload;
    payload.reserve(6U);
    AppendU16(payload, skillId);
    AppendU16(payload, targetHandle);
    AppendU16(payload, attackSequence);
    return Frame{kBattleSkillObjectHitStart.wire, std::move(payload)};
}

Frame BuildSkillFieldHitStartFrame(
    std::uint16_t skillId,
    std::uint32_t x,
    std::uint32_t y,
    std::uint16_t attackSequence) {
    ByteVector payload;
    payload.reserve(12U);
    AppendU16(payload, skillId);
    AppendU32(payload, x);
    AppendU32(payload, y);
    AppendU16(payload, attackSequence);
    return Frame{kBattleSkillFieldHitStart.wire, std::move(payload)};
}

Frame BuildSkillCooldownFrame(std::uint16_t skillId, std::uint32_t cooldownValue) {
    ByteVector payload;
    payload.reserve(6U);
    AppendU16(payload, skillId);
    AppendU32(payload, cooldownValue);
    return Frame{kSkillCooldown.wire, std::move(payload)};
}

}
