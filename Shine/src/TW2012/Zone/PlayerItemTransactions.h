#pragma once

#include "Common/Result.h"
#include "Protocol/TW2012/ItemDbPackets.h"
#include "Protocol/TW2012/ZonePackets.h"
#include "TW2012/Zone/PlayerInventoryState.h"

#include <cstdint>

namespace Shine::TW2012::Zone {

struct PreparedItemRelocate {
    Protocol::TW2012::ItemDbRelocateRequest characterRequest;
    std::uint16_t sourceLocation{};
    std::uint16_t destinationLocation{};
};

[[nodiscard]] Result<PreparedItemRelocate> PrepareItemRelocate(
    const PlayerInventoryState& inventory,
    const Protocol::TW2012::ItemRelocateRequest& clientRequest,
    std::uint16_t lockIndex,
    std::uint32_t compatibilityLot);

}
