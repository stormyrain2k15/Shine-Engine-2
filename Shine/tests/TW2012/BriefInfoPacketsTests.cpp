#include "TestSupport.h"
#include "Protocol/TW2012/BriefInfoPackets.h"
#include "Protocol/TW2012/Opcodes.h"

#include <array>
#include <span>

using namespace Shine;
using namespace Shine::Protocol::TW2012;

int main() {
    CHECK(kBriefInfoRegenMob.normalized == 0x0708);
    CHECK(kBriefInfoRegenMob.wire == 0x1C08);
    CHECK(kBriefInfoMob.normalized == 0x0709);
    CHECK(kBriefInfoMob.wire == 0x1C09);

    BriefInfoRegenMob mob;
    mob.handle = 0x1234;
    mob.mode = 0x02;
    mob.mobId = 0x4567;
    mob.x = 0x11223344U;
    mob.y = 0x55667788U;
    mob.direction = 0xAB;
    mob.flagState = 0x01;
    mob.flag[0] = 0x9A;
    mob.flag[76] = 0xBC;
    mob.animation[0] = static_cast<Byte>('I');
    mob.animation[1] = static_cast<Byte>('D');
    mob.animation[2] = static_cast<Byte>('L');
    mob.animation[3] = static_cast<Byte>('E');

    const auto encoded = EncodeBriefInfoRegenMob(mob);
    CHECK(encoded.size() == kBriefInfoRegenMobSize);
    CHECK(encoded.size() == 124U);
    CHECK(encoded[0] == 0x34);
    CHECK(encoded[1] == 0x12);
    CHECK(encoded[2] == 0x02);
    CHECK(encoded[3] == 0x67);
    CHECK(encoded[4] == 0x45);
    CHECK(encoded[5] == 0x44);
    CHECK(encoded[6] == 0x33);
    CHECK(encoded[7] == 0x22);
    CHECK(encoded[8] == 0x11);
    CHECK(encoded[9] == 0x88);
    CHECK(encoded[10] == 0x77);
    CHECK(encoded[11] == 0x66);
    CHECK(encoded[12] == 0x55);
    CHECK(encoded[13] == 0xAB);
    CHECK(encoded[14] == 0x01);
    CHECK(encoded[15] == 0x9A);
    CHECK(encoded[91] == 0xBC);
    CHECK(encoded[92] == static_cast<Byte>('I'));
    CHECK(encoded[93] == static_cast<Byte>('D'));
    CHECK(encoded[94] == static_cast<Byte>('L'));
    CHECK(encoded[95] == static_cast<Byte>('E'));
    CHECK(encoded[123] == 0x00);

    std::array<BriefInfoRegenMob, 2> mobs{mob, mob};
    mobs[1].handle = 0x4321;
    mobs[1].mobId = 0x7654;
    auto batch = EncodeBriefInfoMobBatch(std::span<const BriefInfoRegenMob>(mobs));
    CHECK(batch.ok());
    if (batch.ok()) {
        CHECK(batch.value().size() == 1U + 2U * kBriefInfoRegenMobSize);
        CHECK(batch.value()[0] == 2U);
        CHECK(batch.value()[1] == 0x34);
        CHECK(batch.value()[2] == 0x12);
        CHECK(batch.value()[1U + kBriefInfoRegenMobSize] == 0x21);
        CHECK(batch.value()[2U + kBriefInfoRegenMobSize] == 0x43);
    }

    std::array<BriefInfoRegenMob, 256> tooMany{};
    CHECK(!EncodeBriefInfoMobBatch(std::span<const BriefInfoRegenMob>(tooMany)).ok());

    return FinishTests("TW2012BriefInfoPacketsTests");
}
