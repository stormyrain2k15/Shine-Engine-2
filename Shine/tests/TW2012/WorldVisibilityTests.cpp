#include "TestSupport.h"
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

    auto visibility = BuildInitialWorldVisibilityFrames(spawns, 0x0100U, 32U);
    CHECK(visibility.ok());
    if (visibility.ok()) {
        CHECK(visibility.value().entityCount == 33U);
        CHECK(visibility.value().frames.size() == 2U);
        CHECK(visibility.value().frames[0].opcode == kBriefInfoMob.wire);
        CHECK(visibility.value().frames[1].opcode == kBriefInfoMob.wire);
        CHECK(visibility.value().frames[0].payload[0] == 32U);
        CHECK(visibility.value().frames[1].payload[0] == 1U);
        CHECK(visibility.value().frames[0].payload.size() == 1U + 32U * kBriefInfoRegenMobSize);
        CHECK(visibility.value().frames[1].payload.size() == 1U + kBriefInfoRegenMobSize);

        // Player handle 0x0100 must be skipped. First world object is 0x0101.
        CHECK(ReadU16(visibility.value().frames[0].payload, 1U) == 0x0101U);
        CHECK(ReadU16(visibility.value().frames[0].payload, 1U + kBriefInfoRegenMobSize) == 0x0102U);

        // Initial presentation deliberately leaves unproven mode/state/direction fields zero.
        const auto& payload = visibility.value().frames[0].payload;
        CHECK(payload[1U + 2U] == 0U);   // mode
        CHECK(payload[1U + 13U] == 0U);  // direction
        CHECK(payload[1U + 14U] == 0U);  // flagstate
    }

    CHECK(!BuildInitialWorldVisibilityFrames(spawns, 1U, 0U).ok());

    return FinishTests("TW2012WorldVisibilityTests");
}
