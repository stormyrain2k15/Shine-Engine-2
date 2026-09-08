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

GateLinkCandidate GateLink(
    std::string map,
    std::uint32_t x,
    std::uint32_t y,
    bool party = true) {
    NpcLinkDefinition link;
    link.argument = "GateRou";
    link.mapServer = map;
    link.mapClient = map;
    link.x = x;
    link.y = y;
    link.levelFrom = 1U;
    link.levelTo = 120U;
    link.party = party;
    return GateLinkCandidate{std::move(link), true};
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

    // Captured successful Zone-0 &linkto transitions prove NC_MAP_LINKSAME_CMD as:
    // u16 MapInfo.ID + u32 X + u32 Y. These are the exact Rou/RouN/Bera values.
    auto gateMaps = GateMapCatalog::BuildForTesting({
        {0U, "Rou", "Roumen", 5323U, 4501U},
        {96U, "Bera", "Bera", 6532U, 1529U},
        {123U, "RouN", "Roumen", 6445U, 8630U},
    });
    CHECK(gateMaps.ok());
    if (gateMaps.ok()) {
        auto rouN = BuildGateLinkSameFrame(GateLink("RouN", 6445U, 8630U), gateMaps.value());
        CHECK(rouN.ok());
        if (rouN.ok()) {
            CHECK(rouN.value().opcode == 0x1809U);
            CHECK(rouN.value().payload == ByteVector({
                0x7BU, 0x00U, 0x2DU, 0x19U, 0x00U,
                0x00U, 0xB6U, 0x21U, 0x00U, 0x00U}));
        }
        auto rou = BuildGateLinkSameFrame(GateLink("Rou", 5323U, 4501U), gateMaps.value());
        CHECK(rou.ok());
        if (rou.ok()) {
            CHECK(rou.value().payload == ByteVector({
                0x00U, 0x00U, 0xCBU, 0x14U, 0x00U,
                0x00U, 0x95U, 0x11U, 0x00U, 0x00U}));
        }
        auto bera = BuildGateLinkSameFrame(GateLink("Bera", 6532U, 1529U), gateMaps.value());
        CHECK(bera.ok());
        if (bera.ok()) {
            CHECK(bera.value().payload == ByteVector({
                0x60U, 0x00U, 0x84U, 0x19U, 0x00U,
                0x00U, 0xF9U, 0x05U, 0x00U, 0x00U}));
        }

        GateUiStrings strings{"Move to %s?", "Yes", "No"};
        // Retail Roumen ordinary Gate rows carry LinkTable Party=1. Instance/expedition
        // behavior is selected by the distinct NPC role/family, not this byte alone.
        std::vector<GateLinkCandidate> singleLinks{GateLink("RouN", 6000U, 8000U, true)};
        auto single = BuildGatePrompt(
            0x1234U, 6473U, 10507U, 50U, singleLinks, gateMaps.value(), strings);
        CHECK(single.ok());
        if (single.ok()) {
            CHECK(single.value().kind == GatePromptKind::SingleConfirm);
            CHECK(single.value().frame.opcode == 0x3C01U);
            CHECK(single.value().frame.payload.size() == 208U);
            auto yes = ResolveGateServerMenuAck(single.value(), ByteVector{0U});
            CHECK(yes.ok());
            if (yes.ok()) CHECK(yes.value().has_value());
            auto no = ResolveGateServerMenuAck(single.value(), ByteVector{1U});
            CHECK(no.ok());
            if (no.ok()) CHECK(!no.value().has_value());
        }

        std::vector<GateLinkCandidate> multiLinks{
            GateLink("Rou", 1U, 2U), GateLink("Bera", 3U, 4U)};
        auto multi = BuildGatePrompt(
            0x1234U, 6473U, 10507U, 50U, multiLinks, gateMaps.value(), strings);
        CHECK(multi.ok());
        if (multi.ok()) {
            CHECK(multi.value().kind == GatePromptKind::MultiSelect);
            CHECK(multi.value().frame.opcode == 0x181FU);
            CHECK(multi.value().frame.payload.size() == 73U);
            ByteVector selected(12U, 0U);
            selected[0] = 'B';
            selected[1] = 'e';
            selected[2] = 'r';
            selected[3] = 'a';
            auto result = ResolveGateMultiLinkSelection(multi.value(), selected);
            CHECK(result.ok());
            if (result.ok()) {
                CHECK(result.value().ack.opcode == 0x1820U);
                CHECK(result.value().ack.payload == ByteVector({0x28U, 0x20U}));
                CHECK(result.value().destination.has_value());
            }
        }
    }

    CHECK(ValidateMapLoginComplete(ByteVector(32U, 0U)).ok());
    CHECK(!ValidateMapLoginComplete(ByteVector(31U, 0U)).ok());

    return FinishTests("TW2012WorldVisibilityTests");
}
