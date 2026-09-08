#include "TestSupport.h"
#include "Protocol/TW2012/BriefInfoPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "TW2012/Data/WorldSpawnCatalog.h"
#include "TW2012/Zone/WorldInteraction.h"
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

std::uint32_t ReadU32(ByteView input, std::size_t offset) {
    return static_cast<std::uint32_t>(input[offset]) |
        (static_cast<std::uint32_t>(input[offset + 1]) << 8U) |
        (static_cast<std::uint32_t>(input[offset + 2]) << 16U) |
        (static_cast<std::uint32_t>(input[offset + 3]) << 24U);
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
    spawns[0].maxHp = 444U;
    spawns[0].maxSp = 55U;
    spawns[0].level = 11U;
    spawns[32].npcMenu = true;
    spawns[32].npcRole = "Gate";
    spawns[32].npcRoleArg0 = "GateRou1";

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

        // Client interaction requests carry exactly one little-endian world handle.
        const ByteVector validHandle{0x01U, 0x01U};
        auto parsed = ParseWorldObjectHandle(validHandle);
        CHECK(parsed.ok());
        if (parsed.ok()) CHECK(parsed.value() == 0x0101U);
        CHECK(!ParseWorldObjectHandle(ByteVector{0x01U}).ok());
        CHECK(!ParseWorldObjectHandle(ByteVector{0x01U, 0x01U, 0x00U}).ok());

        const auto* entity = FindVisibleWorldEntity(visibility.value().entities, 0x0101U);
        CHECK(entity != nullptr);
        CHECK(FindVisibleWorldEntity(visibility.value().entities, 0x7777U) == nullptr);
        if (entity) {
            // Exact CN2012 NC_BAT_TARGETINFO_CMD is 24 bytes total: opcode + 22-byte payload.
            auto target = BuildTargetInfoFrame(*entity);
            CHECK(target.ok());
            if (target.ok()) {
                CHECK(target.value().opcode == 0x2402U);
                CHECK(target.value().payload.size() == 22U);
                CHECK(target.value().payload[0] == 0U);
                CHECK(ReadU16(target.value().payload, 1U) == 0x0101U);
                CHECK(ReadU32(target.value().payload, 3U) == 444U);
                CHECK(ReadU32(target.value().payload, 7U) == 444U);
                CHECK(ReadU32(target.value().payload, 11U) == 55U);
                CHECK(ReadU32(target.value().payload, 15U) == 55U);
                CHECK(target.value().payload[19U] == 0U);
                CHECK(ReadU16(target.value().payload, 20U) == 0U);
            }
        }

        // Exact CN2012 NPCMENUOPEN server packet is opcode 0x201C + uint16 NPC handle.
        const auto menu = BuildNpcMenuOpenFrame(0x0121U);
        CHECK(menu.opcode == 0x201CU);
        CHECK(menu.payload.size() == 2U);
        CHECK(ReadU16(menu.payload, 0U) == 0x0121U);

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
