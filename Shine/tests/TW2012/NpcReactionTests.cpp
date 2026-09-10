#include "TestSupport.h"
#include "Protocol/TW2012/NpcActionPackets.h"
#include "TW2012/Data/NpcReactionCatalog.h"
#include "TW2012/Zone/NpcReactionState.h"

using namespace Shine;

int main() {
    using namespace Protocol::TW2012;
    using namespace TW2012::Data;
    using namespace TW2012::Zone;

    CHECK(kNpcActionCommand.wire == 0x2072U);

    const auto payload = EncodeNpcActionCommand(NpcActionCommand{
        static_cast<std::uint8_t>(NpcReactionType::Buy),
        0x1234U,
        800000U,
    });
    CHECK(payload.size() == 7U);
    CHECK(payload[0] == 0x01U);
    CHECK(payload[1] == 0x34U);
    CHECK(payload[2] == 0x12U);
    CHECK(payload[3] == 0x00U);
    CHECK(payload[4] == 0x35U);
    CHECK(payload[5] == 0x0CU);
    CHECK(payload[6] == 0x00U);

    auto catalog = NpcReactionCatalog::BuildForTesting({
        {NpcReactionType::Buy, "LC_Machine", 800000U},
    });
    CHECK(catalog.rowCount() == 1U);
    CHECK(catalog.Find(NpcReactionType::Buy, "LC_Machine") != nullptr);
    CHECK(catalog.Find(NpcReactionType::Buy, "OtherNpc") == nullptr);

    NpcReactionState reaction;
    CHECK(!reaction.armed());
    reaction.Arm(0x1234U, "LC_Machine");
    CHECK(reaction.armed());

    auto frame = reaction.Complete(NpcReactionType::Buy, catalog);
    CHECK(frame.has_value());
    if (frame) {
        CHECK(frame->opcode == 0x2072U);
        CHECK(frame->payload == payload);
    }
    CHECK(!reaction.armed());

    // Native so_ply_NpcReaction leaves nReactionNpcHandle armed when no
    // ReactionType row matches, and only clears it after a matching action.
    reaction.Arm(0x2222U, "NoReactionRow");
    CHECK(!reaction.Complete(NpcReactionType::Buy, catalog).has_value());
    CHECK(reaction.armed());
    reaction.Clear();
    CHECK(!reaction.armed());

    return FinishTests("TW2012NpcReactionTests");
}
