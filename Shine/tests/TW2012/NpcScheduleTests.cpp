#include "TestSupport.h"
#include "Protocol/TW2012/EventNpcPackets.h"
#include "TW2012/Data/NpcScheduleCatalog.h"
#include "TW2012/WorldManager/NpcScheduleServer.h"

#include <ctime>

using namespace Shine;

int main() {
    using namespace Protocol::TW2012;
    using namespace TW2012::Data;
    using namespace TW2012::WorldManager;

    CHECK(kEventNpcStandStartZone.wire == 0x086AU);
    CHECK(kEventNpcStandEndZone.wire == 0x086BU);
    CHECK(kEventNpcStandStartClient.wire == 0x086CU);
    CHECK(kEventNpcStandEndClient.wire == 0x086DU);

    auto packet = BuildEventNpcFrame(kEventNpcStandStartZone.wire, "EventMerchant");
    CHECK(packet.ok());
    if (packet.ok()) {
        CHECK(packet.value().payload.size() == 32U);
        CHECK(packet.value().payload[0] == 'E');
        CHECK(packet.value().payload[12] == 't');
        CHECK(packet.value().payload[13] == 0U);
    }
    CHECK(!BuildEventNpcFrame(kEventNpcStandStartZone.wire,
        "123456789012345678901234567890123").ok());

    auto catalog = NpcScheduleCatalog::BuildForTesting({
        {"EventMerchant", 2012U, 6U, 1U, 12U, 0U, 24U, 2U, true},
    });
    CHECK(catalog.rowCount() == 1U);

    constexpr std::time_t start = 1000;
    constexpr std::time_t end = 2000;
    constexpr std::time_t cycle = 3600;
    auto schedule = NpcScheduleServer::BuildForTesting({
        {"EventMerchant", false, start, end, cycle, true},
    });

    CHECK(schedule.Process(999).empty());
    auto started = schedule.Process(start);
    CHECK(started.size() == 1U);
    if (!started.empty()) {
        CHECK(started[0].kind == NpcScheduleTransitionKind::StandStart);
        CHECK(started[0].mobIndex == "EventMerchant");
        CHECK(started[0].notifyClients);
    }
    CHECK(schedule.Process(1500).empty());
    CHECK(schedule.ActiveStateForZone().size() == 1U);

    auto ended = schedule.Process(end);
    CHECK(ended.size() == 1U);
    if (!ended.empty()) CHECK(ended[0].kind == NpcScheduleTransitionKind::StandEnd);
    CHECK(schedule.ActiveStateForZone().empty());

    // Native enss_Process calls StandStart then StandEnd. If a processing tick
    // arrives after an entire window, both transitions occur in the same tick
    // before the next cycle is rolled forward.
    auto delayed = NpcScheduleServer::BuildForTesting({
        {"LateNpc", false, 1000, 1100, 3600, false},
    });
    auto both = delayed.Process(1200);
    CHECK(both.size() == 2U);
    if (both.size() == 2U) {
        CHECK(both[0].kind == NpcScheduleTransitionKind::StandStart);
        CHECK(both[1].kind == NpcScheduleTransitionKind::StandEnd);
    }

    return FinishTests("TW2012NpcScheduleTests");
}
