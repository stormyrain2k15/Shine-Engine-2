#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"

#include <array>
#include <cstdint>
#include <span>

namespace Shine::Protocol::TW2012 {

enum class NpcShopKind : std::uint8_t {
    Weapon,
    Skill,
    Item,
};

struct NpcShopMenuEntry {
    std::uint8_t slot{};
    std::uint16_t itemId{};
};

[[nodiscard]] Result<std::uint8_t> ParseNpcMenuOpenAck(ByteView payload);

[[nodiscard]] Result<Frame> BuildNpcShopTableFrame(
    NpcShopKind kind,
    std::uint16_t npcHandle,
    std::span<const NpcShopMenuEntry> entries);

// Retail TW2012 StoreManager continuation captured on 2026-09-08. The
// original Zone sends four NC_MENU_OPENSTORAGE_CMD frames in page order
// 3,0,1,2. Keep the packed 13-byte payload exact until more captures prove
// semantic names for every field.
[[nodiscard]] std::array<Frame, 4> BuildNpcStorageOpenFrames();

}
