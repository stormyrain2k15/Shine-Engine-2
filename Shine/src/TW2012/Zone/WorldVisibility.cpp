#include "TW2012/Zone/WorldVisibility.h"

#include "Protocol/TW2012/BriefInfoPackets.h"
#include "Protocol/TW2012/Opcodes.h"

#include <algorithm>
#include <limits>

namespace Shine::TW2012::Zone {
namespace {

std::uint16_t NextObjectHandle(std::uint16_t& next, std::uint16_t playerHandle) {
    for (;;) {
        const auto candidate = next++;
        if (next == 0U || next == 0xFFFFU) next = 1U;
        if (candidate == 0U || candidate == 0xFFFFU || candidate == playerHandle) continue;
        return candidate;
    }
}

}

Result<WorldVisibilityFrames> BuildInitialWorldVisibilityFrames(
    std::span<const Data::WorldVisualSpawn> spawns,
    std::uint16_t playerHandle,
    std::size_t maxPerBatch) {
    using namespace Protocol::TW2012;

    if (maxPerBatch == 0U || maxPerBatch > std::numeric_limits<std::uint8_t>::max()) {
        return Result<WorldVisibilityFrames>::Failure("world visibility batch size is outside u8 range");
    }

    WorldVisibilityFrames result;
    result.entityCount = spawns.size();
    result.frames.reserve((spawns.size() + maxPerBatch - 1U) / maxPerBatch);

    std::uint16_t nextHandle = 0x0100U;
    std::vector<BriefInfoRegenMob> records;
    records.reserve(maxPerBatch);

    for (std::size_t offset = 0; offset < spawns.size();) {
        records.clear();
        const auto end = std::min(spawns.size(), offset + maxPerBatch);
        for (std::size_t i = offset; i < end; ++i) {
            const auto& spawn = spawns[i];
            BriefInfoRegenMob record;
            record.handle = NextObjectHandle(nextHandle, playerHandle);
            record.mode = 0;
            record.mobId = spawn.mobId;
            record.x = spawn.x;
            record.y = spawn.y;
            // The source files carry signed degrees/ranges, but the retail u8
            // direction conversion is not proven yet. Zero is intentional for
            // this presentation-only probe rather than inventing a transform.
            record.direction = 0;
            record.flagState = 0;
            records.push_back(record);
        }

        auto payload = EncodeBriefInfoMobBatch(records);
        if (!payload.ok()) return Result<WorldVisibilityFrames>::Failure(payload.error());
        result.frames.push_back(Protocol::Frame{kBriefInfoMob.wire, std::move(payload).value()});
        offset = end;
    }

    return Result<WorldVisibilityFrames>::Success(std::move(result));
}

}
