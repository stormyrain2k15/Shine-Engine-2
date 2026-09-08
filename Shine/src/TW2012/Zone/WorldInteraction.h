#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "TW2012/Zone/WorldVisibility.h"

#include <cstdint>
#include <span>

namespace Shine::TW2012::Zone {

[[nodiscard]] Result<std::uint16_t> ParseWorldObjectHandle(ByteView payload);

[[nodiscard]] const VisibleWorldEntity* FindVisibleWorldEntity(
    std::span<const VisibleWorldEntity> entities,
    std::uint16_t handle) noexcept;

[[nodiscard]] Result<Protocol::Frame> BuildTargetInfoFrame(
    const VisibleWorldEntity& entity);

[[nodiscard]] Protocol::Frame BuildNpcMenuOpenFrame(std::uint16_t handle);

}
