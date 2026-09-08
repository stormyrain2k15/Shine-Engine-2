#include "TW2012/Zone/WorldVisibility.h"

#include "Protocol/TW2012/BriefInfoPackets.h"
#include "Protocol/TW2012/Opcodes.h"

#include <algorithm>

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

    if (maxPerBatch == 0U) {
        return Result<WorldVisibilityFrames>::Failure("world visibility batch size cannot be zero");
    }

    // Exact CN2012 Zone bixm_Exchange flushes its NC_BRIEFINFO_MOB_CMD
    // packet at 0x1E records. Treat the caller value as a requested upper
    // bound, but never exceed the retail wire maximum.
    const auto batchSize = std::min(maxPerBatch, kRetailBriefInfoMobBatchMax);

    WorldVisibilityFrames result;
    result.frames.reserve((spawns.size() + batchSize - 1U) / batchSize);
    result.entities.reserve(spawns.size());

    std::uint16_t nextHandle = 0x0100U;
    std::vector<BriefInfoRegenMob> records;
    records.reserve(batchSize);

    for (std::size_t offset = 0; offset < spawns.size();) {
        records.clear();
        const auto end = std::min(spawns.size(), offset + batchSize);
        for (std::size_t i = offset; i < end; ++i) {
            const auto& spawn = spawns[i];
            BriefInfoRegenMob record;
            record.handle = NextObjectHandle(nextHandle, playerHandle);
            record.mode = 0;
            record.mobId = spawn.mobId;
            record.x = spawn.x;
            record.y = spawn.y;
            // Direction conversion is not required for object creation. Keep
            // this neutral until its exact source semantics are wired separately.
            record.direction = 0;
            record.flagState = 0;
            records.push_back(record);
            result.entities.push_back(VisibleWorldEntity{record.handle, spawn});
        }

        auto payload = EncodeBriefInfoMobBatch(records);
        if (!payload.ok()) return Result<WorldVisibilityFrames>::Failure(payload.error());
        result.frames.push_back(Protocol::Frame{kBriefInfoMob.wire, std::move(payload).value()});
        offset = end;
    }

    result.entityCount = result.entities.size();
    return Result<WorldVisibilityFrames>::Success(std::move(result));
}

}
