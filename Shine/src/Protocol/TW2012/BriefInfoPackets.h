#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace Shine::Protocol::TW2012 {

inline constexpr std::size_t kBriefInfoFlagBytes = 76U;
inline constexpr std::size_t kBriefInfoAnimationBytes = 32U;
inline constexpr std::size_t kBriefInfoRegenMobSize = 123U;

struct BriefInfoRegenMob {
    std::uint16_t handle{};
    std::uint8_t mode{};
    std::uint16_t mobId{};
    std::uint32_t x{};
    std::uint32_t y{};
    std::uint8_t direction{};
    std::uint8_t flagState{};
    std::array<Byte, kBriefInfoFlagBytes> flag{};
    std::array<Byte, kBriefInfoAnimationBytes> animation{};
};

[[nodiscard]] ByteVector EncodeBriefInfoRegenMob(const BriefInfoRegenMob& mob);
[[nodiscard]] Result<ByteVector> EncodeBriefInfoMobBatch(
    std::span<const BriefInfoRegenMob> mobs);

}
