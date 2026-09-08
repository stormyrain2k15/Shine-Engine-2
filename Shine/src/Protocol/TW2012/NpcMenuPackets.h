#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"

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

}
