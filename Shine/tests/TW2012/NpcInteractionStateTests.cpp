#include "TestSupport.h"
#include "TW2012/Zone/NpcInteractionState.h"

using namespace Shine;
using namespace Shine::TW2012::Zone;

int main() {
    NpcInteractionState state;
    CHECK(state.pending() == nullptr);

    state.Begin(PendingNpcInteraction{
        0x0137U, 31U, "RouSkillRubi", "Merchant", "Skill"});
    CHECK(state.pending() != nullptr);
    if (state.pending()) {
        CHECK(state.pending()->handle == 0x0137U);
        CHECK(state.pending()->mobId == 31U);
        CHECK(state.pending()->roleArgument == "Skill");
    }

    const ByteVector wrong{0U};
    auto rejected = state.ConsumeMenuAck(wrong);
    CHECK(!rejected.ok());
    CHECK(state.pending() != nullptr);

    const ByteVector ack{1U};
    auto accepted = state.ConsumeMenuAck(ack);
    CHECK(accepted.ok());
    if (accepted.ok()) {
        CHECK(accepted.value().sourceName == "RouSkillRubi");
        CHECK(accepted.value().role == "Merchant");
        CHECK(accepted.value().roleArgument == "Skill");
    }
    CHECK(state.pending() == nullptr);

    CHECK(!state.ConsumeMenuAck(ack).ok());

    return FinishTests("TW2012NpcInteractionStateTests");
}
