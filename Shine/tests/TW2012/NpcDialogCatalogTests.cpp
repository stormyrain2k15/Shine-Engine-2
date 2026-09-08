#include "TestSupport.h"
#include "TW2012/Data/NpcDialogCatalog.h"

using namespace Shine::TW2012::Data;

int main() {
    auto catalog = NpcDialogCatalog::BuildForTesting({
        {29U, "Hello [BUTTON_NPC]=[Shop][server_ack 1] [opendlg itemupgrade]"},
        {29U, "Second row [linkto 42]"},
        {0U, "placeholder"},
        {0U, "second placeholder [server_ack 1]"},
        {31U, "Skill [BUTTON_NPC]=[Learn][server_ack 1]"},
    });

    CHECK(catalog.rowCount() == 5U);
    CHECK(catalog.rowsFor(29U).size() == 2U);
    CHECK(catalog.rowsFor(0U).size() == 2U);
    CHECK(catalog.hasServerAck(29U, 1U));
    CHECK(catalog.hasServerAck(0U, 1U));
    CHECK(!catalog.hasServerAck(29U, 2U));
    CHECK(!catalog.hasServerAck(99U, 1U));

    const auto actions = catalog.actionsFor(29U);
    bool sawAck = false;
    bool sawOpen = false;
    bool sawLink = false;
    for (const auto& action : actions) {
        if (action.command == "server_ack" && action.argument == "1") sawAck = true;
        if (action.command == "opendlg" && action.argument == "itemupgrade") sawOpen = true;
        if (action.command == "linkto" && action.argument == "42") sawLink = true;
    }
    CHECK(sawAck);
    CHECK(sawOpen);
    CHECK(sawLink);

    return FinishTests("TW2012NpcDialogCatalogTests");
}
