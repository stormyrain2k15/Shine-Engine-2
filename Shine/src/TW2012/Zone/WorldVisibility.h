#pragma once

#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "TW2012/Data/WorldSpawnCatalog.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace Shine::TW2012::Zone {

inline constexpr std::size_t kRetailBriefInfoMobBatchMax = 30U;

struct VisibleWorldEntity {
    std::uint16_t handle{};
    Data::WorldVisualSpawn spawn;
};

struct WorldVisibilityFrames {
    std::size_t entityCount{};
    std::vector<Protocol::Frame> frames;
    std::vector<VisibleWorldEntity> entities;
};

[[nodiscard]] Result<WorldVisibilityFrames> BuildInitialWorldVisibilityFrames(
    std::span<const Data::WorldVisualSpawn> spawns,
    std::uint16_t playerHandle,
    std::size_t maxPerBatch = kRetailBriefInfoMobBatchMax);

}
