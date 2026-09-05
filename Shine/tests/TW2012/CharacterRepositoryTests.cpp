#include "TestSupport.h"
#include "TW2012/WorldManager/CharacterRepository.h"

int main() {
    using namespace Shine::TW2012::WorldManager;

    auto success = ClassifyCharacterCreateOutput(42);
    CHECK(success.status == CharacterCreateStatus::Success);
    CHECK(success.charNo == 42);

    auto occupied = ClassifyCharacterCreateOutput(-1);
    CHECK(occupied.status == CharacterCreateStatus::SlotOccupied);
    CHECK(occupied.charNo == 0);

    CHECK(ClassifyCharacterCreateOutput(0).status == CharacterCreateStatus::Failed);
    CHECK(ClassifyCharacterCreateOutput(-2).status == CharacterCreateStatus::Failed);
    CHECK(ClassifyCharacterCreateOutput(-3).status == CharacterCreateStatus::Failed);
    CHECK(ClassifyCharacterCreateOutput(-4).status == CharacterCreateStatus::Failed);

    CHECK(ClientCreateError(CharacterCreateStatus::Failed) == 130);
    CHECK(ClientCreateError(CharacterCreateStatus::InvalidClass) == 131);
    CHECK(ClientCreateError(CharacterCreateStatus::NameTaken) == 132);
    CHECK(ClientCreateError(CharacterCreateStatus::SlotOccupied) == 133);
    CHECK(ClientCreateError(CharacterCreateStatus::BackendUnavailable) == 130);

    return FinishTests("TW2012CharacterRepositoryTests");
}
