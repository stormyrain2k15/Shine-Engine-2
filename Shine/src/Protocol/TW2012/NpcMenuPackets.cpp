#include "Protocol/TW2012/NpcMenuPackets.h"

#include "Protocol/TW2012/Opcodes.h"

#include <limits>

namespace Shine::Protocol::TW2012 {
namespace {

void AppendU16(ByteVector& output, std::uint16_t value) {
    output.push_back(static_cast<Byte>(value & 0xFFU));
    output.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
}

Opcode ShopTableOpcode(NpcShopKind kind) {
    switch (kind) {
    case NpcShopKind::Weapon: return kMenuShopTableWeapon.wire;
    case NpcShopKind::Skill:  return kMenuShopTableSkill.wire;
    case NpcShopKind::Item:   return kMenuShopTableItem.wire;
    }
    return kMenuShopTableItem.wire;
}

}

Result<std::uint8_t> ParseNpcMenuOpenAck(ByteView payload) {
    if (payload.size() != 1U) {
        return Result<std::uint8_t>::Failure(
            "TW2012 NPCMENUOPEN_ACK payload must be exactly one byte");
    }
    return Result<std::uint8_t>::Success(payload.front());
}

Result<Frame> BuildNpcShopTableFrame(
    NpcShopKind kind,
    std::uint16_t npcHandle,
    std::span<const NpcShopMenuEntry> entries) {
    if (npcHandle == 0U || npcHandle == 0xFFFFU) {
        return Result<Frame>::Failure("TW2012 NPC shop requires a valid NPC handle");
    }
    // Original NPCItemList allocates 3004 bytes: 4-byte header plus at most
    // 1000 packed 3-byte MENUITEM records.
    if (entries.size() > 1000U) {
        return Result<Frame>::Failure("TW2012 NPC shop item count exceeds retail table capacity");
    }

    ByteVector payload;
    payload.reserve(4U + entries.size() * 3U);
    AppendU16(payload, static_cast<std::uint16_t>(entries.size()));
    AppendU16(payload, npcHandle);
    for (const auto& entry : entries) {
        payload.push_back(entry.slot);
        AppendU16(payload, entry.itemId);
    }
    return Result<Frame>::Success(Frame{ShopTableOpcode(kind), std::move(payload)});
}

std::array<Frame, 4> BuildNpcStorageOpenFrames() {
    constexpr std::array<std::uint8_t, 4> kRetailPageOrder{3U, 0U, 1U, 2U};
    std::array<Frame, 4> frames;

    for (std::size_t i = 0; i < frames.size(); ++i) {
        ByteVector payload(13U, 0U);
        payload[8] = 0x10U;
        payload[9] = kRetailPageOrder[i];
        frames[i] = Frame{ComposeWireOpcode(0x0F08U), std::move(payload)};
    }
    return frames;
}

}
