#include "TestSupport.h"
#include "Protocol/TW2012/BriefInfoPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "TW2012/Data/WorldSpawnCatalog.h"
#include "TW2012/Zone/WorldVisibility.h"

#include <cstddef>
#include <vector>

using namespace Shine;
using namespace Shine::Protocol::TW2012;
using namespace Shine::TW2012::Data;
using namespace Shine::TW2012::Zone;

namespace {

std::uint16_t ReadU16(ByteView input, std::size_t offset) {
    return static_cast<std::uint16_t>(input[offset]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(input[offset + 1]) << 8U);
}

}

int main() {
    std::vector<WorldVisualSpawn> spawns;
    for (std::uint32_t i = 0; i < 33U; ++i) {
        spawns.push_back(WorldVisualSpawn{
            "Spawn" + std::to_string(i),
            static_cast<std::uint16_t>(100U + i),
            "RouN",
            5000U + i,
            6000U + i,
            90,
            i == 32U ? WorldVisualSpawnKind::Npc : WorldVisualSpawnKind::Mob,
        });
    }

    // Exact CN2012 Zone bixm_Exchange flushes at 0x1E (30) records.
    auto visibility = BuildInitialWorldVisibilityFrames(spawns, 0x0100U);
    CHECK(visibility.ok());
    if (visibility.ok()) {
        CHECK(visibility.value().entityCount == 33U);
        CHECK(visibility.value().frames.size() == 2U);
        CHECK(visibility.value().frames[0].opcode == kBriefInfoMob.wire);
        CHECK(visibility.value().frames[1].opcode == kBriefInfoMob.wire);
        CHECK(visibility.value().frames[0].payload[0] == 30U);
        CHECK(visibility.value().frames[1].payload[0] == 3U);
        CHECK(visibility.value().frames[0].payload.size() == 1U + 30U * kBriefInfoRegenMobSize);
        CHECK(visibility.value().frames[1].payload.size() == 1U + 3U * kBriefInfoRegenMobSize);

        // Player handle 0x0100 must be skipped. First world object is 0x0101.
        CHECK(ReadU16(visibility.value().frames[0].payload, 1U) == 0x0101U);
        CHECK(ReadU16(visibility.value().frames[0].payload, 1U + kBriefInfoRegenMobSize) == 0x0102U);

        // Runtime interaction must retain the exact handle-to-source mapping used on the wire.
        CHECK(visibility.value().entities.size() == 33U);
        CHECK(visibility.value().entities[0].handle == 0x0101U);
        CHECK(visibility.value().entities[0].spawn.sourceName == "Spawn0");
        CHECK(visibility.value().entities[0].spawn.mobId == 100U);
        CHECK(visibility.value().entities[32].handle == 0x0121U);
        CHECK(visibility.value().entities[32].spawn.kind == WorldVisualSpawnKind::Npc);

        // Exact CN2012 initial mob regeneration uses mode=0 and flagstate=0.
        const auto& payload = visibility.value().frames[0].payload;
        CHECK(payload[1U + 2U] == 0U);   // mode
        CHECK(payload[1U + 13U] == 0U);  // direction probe remains neutral
        CHECK(payload[1U + 14U] == 0U);  // flagstate
    }

    CHECK(!BuildInitialWorldVisibilityFrames(spawns, 1U, 0U).ok());

    // Callers may request a larger batch, but the wire path must still cap at retail 30.
    auto oversized = BuildInitialWorldVisibilityFrames(spawns, 1U, 31U);
    CHECK(oversized.ok());
    if (oversized.ok()) {
        CHECK(oversized.value().frames.size() == 2U);
        CHECK(oversized.value().frames[0].payload[0] == 30U);
        CHECK(oversized.value().frames[1].payload[0] == 3U);
    }

    return FinishTests("TW2012WorldVisibilityTests");
}
