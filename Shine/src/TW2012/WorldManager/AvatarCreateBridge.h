#pragma once

#include "Common/Result.h"
#include "Protocol/Frame.h"

#include <cstdint>
#include <string_view>

namespace Shine::TW2012::WorldManager {

[[nodiscard]] Result<Protocol::Frame> BuildClientAvatarCreateResponse(
    const Protocol::Frame& characterResponse,
    std::uint16_t expectedSessionHandle,
    std::string_view expectedName);

}
