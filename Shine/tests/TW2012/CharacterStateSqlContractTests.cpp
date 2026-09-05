#include "TestSupport.h"
#include "TW2012/CharacterService/CharacterStateSqlContract.h"

int main() {
    using namespace Shine::TW2012::CharacterService::CharacterStateSql;

    CHECK(kColumnCount == 29);
    CHECK(kAuxiliary == 1);
    CHECK(kSlot == 2);
    CHECK(kCharacterId == 3);
    CHECK(kLevel == 4);
    CHECK(kExperience == 5);
    CHECK(kCurrentHp == 6);
    CHECK(kCurrentSp == 7);
    CHECK(kLegacyField == 8);
    CHECK(kHpStone == 9);
    CHECK(kSpStone == 10);
    CHECK(kPowerStone == 11);
    CHECK(kGuardStone == 12);
    CHECK(kCen == 13);
    CHECK(kFame == 14);
    CHECK(kFlags == 15);
    CHECK(kAdminLevel == 16);
    CHECK(kCurrentMap == 17);
    CHECK(kX == 18);
    CHECK(kY == 19);
    CHECK(kDirection == 20);
    CHECK(kPrisonMinutes == 21);
    CHECK(kPkCount == 22);
    CHECK(kPkYellowTime == 23);
    CHECK(kStrength == 24);
    CHECK(kConstitute == 25);
    CHECK(kDexterity == 26);
    CHECK(kIntelligence == 27);
    CHECK(kMentalPower == 28);
    CHECK(kRedistributePoint == 29);

    return FinishTests("TW2012CharacterStateSqlContractTests");
}
