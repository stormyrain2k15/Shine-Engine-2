#include "TestSupport.h"
#include "Protocol/TW2012/MiscPackets.h"
#include "Protocol/TW2012/Opcodes.h"

#include <cstdint>

using namespace Shine::Protocol::TW2012;

int main() {
    CHECK(ComposeWireOpcode(0x0301) == 0x0C01);
    CHECK(ComposeWireOpcode(0x033D) == 0x0C3D);
    CHECK(ComposeWireOpcode(0x0207) == 0x0807);
    CHECK(kVersionRequest.wire == 0x0C01);
    CHECK(kTwLoginRequest.wire == 0x0C3D);
    CHECK(kSeedAck.wire == 0x0807);
    CHECK(kLoginAck.wire == 0x0C0A);
    CHECK(kLoginFailAck.wire == 0x0C09);
    CHECK(kWorldSelectRequest.normalized == 0x030B);
    CHECK(kWorldSelectRequest.wire == 0x0C0B);
    CHECK(kWorldSelectAck.normalized == 0x030C);
    CHECK(kWorldSelectAck.wire == 0x0C0C);
    CHECK(kVersionAllowedAck.normalized == 0x0303);
    CHECK(kVersionAllowedAck.wire == 0x0C03);
    CHECK(kXTrapRequest.wire == 0x0C04);
    CHECK(kXTrapAck.wire == 0x0C05);
    CHECK(kWorldStatusRequest.wire == 0x0C1B);
    CHECK(kWorldStatusAck.wire == 0x0C1C);

    CHECK(kTimeFromWorld.normalized == 0x0221);
    CHECK(kTimeFromWorld.wire == 0x0821);
    CHECK(kServerTimeNotify.normalized == 0x0249);
    CHECK(kServerTimeNotify.wire == 0x0849);

    const ServerTimeFields serverTime{
        .second = 17,
        .minute = 25,
        .hour = 20,
        .monthDay = 10,
        .month = 8,
        .year = 126,
        .weekDay = 4,
        .yearDay = 252,
        .isDst = -1,
    };
    const auto timeFromWorld = EncodeTimeFromWorld(serverTime);
    CHECK(timeFromWorld.size() == kTimeFromWorldPayloadSize);
    CHECK(timeFromWorld[0] == 17);
    CHECK(timeFromWorld[4] == 25);
    CHECK(timeFromWorld[8] == 20);
    CHECK(timeFromWorld[32] == 0xFF);
    CHECK(timeFromWorld[35] == 0xFF);

    const auto decodedTime = DecodeTimeFromWorld(timeFromWorld);
    CHECK(decodedTime.ok());
    if (decodedTime.ok()) {
        CHECK(decodedTime.value().year == 126);
        CHECK(decodedTime.value().isDst == -1);
    }
    CHECK(!DecodeTimeFromWorld(
        Shine::ByteView(timeFromWorld.data(), timeFromWorld.size() - 1)).ok());

    const auto serverTimeNotify =
        EncodeServerTimeNotify(serverTime, static_cast<std::int8_t>(-8));
    CHECK(serverTimeNotify.size() == kServerTimeNotifyPayloadSize);
    CHECK(serverTimeNotify[36] == 0xF8);

    // 2026-09-08 TW retail long-run capture: combat, items, storage, quest,
    // skill cooldown and auction traffic. Names/sizes are cross-checked with
    // the original Fiesta protocol table rather than inferred from opcode order.
    CHECK(kBriefInfoAbStateChange.wire == 0x1C18);
    CHECK(kBriefInfoAbStateChangeList.wire == 0x1C19);
    CHECK(kBattleAbStateSet.wire == 0x2427);
    CHECK(kBattleAbStateReset.wire == 0x2428);
    CHECK(kBattleAbStateInform.wire == 0x2429);
    CHECK(kBattleAbStateInformNoEffect.wire == 0x242A);
    CHECK(kBattleSkillCastSuccessAck.wire == 0x2435);
    CHECK(kBattleSkillObjectCastRequest.wire == 0x2440);
    CHECK(kBattleSkillFieldCastRequest.wire == 0x2441);
    CHECK(kBattleSkillObjectHitStart.wire == 0x244E);
    CHECK(kBattleSkillFieldHitStart.wire == 0x2450);
    CHECK(kBattleSkillHitDamage.wire == 0x2452);
    CHECK(kBattleSkillHitBlast.wire == 0x2457);

    CHECK(kItemBuyRequest.wire == 0x3003);
    CHECK(kItemBuyAck.wire == 0x3004);
    CHECK(kItemPickRequest.wire == 0x3009);
    CHECK(kItemPickAck.wire == 0x300A);
    CHECK(kItemRelocateRequest.wire == 0x300B);
    CHECK(kItemRelocateAck.wire == 0x300C);
    CHECK(kItemEquipRequest.wire == 0x300F);
    CHECK(kItemEquipAck.wire == 0x3011);
    CHECK(kItemUseRequest.wire == 0x3015);
    CHECK(kItemUseAck.wire == 0x3016);
    CHECK(kItemAutoArrangeRequest.wire == 0x304A);
    CHECK(kItemAutoArrangeAck.wire == 0x304B);
    CHECK(kItemAccountStorageClose.wire == 0x304D);

    CHECK(kMenuOpenStorage.wire == 0x3C08);
    CHECK(kQuestScriptCommand.wire == 0x4401);
    CHECK(kQuestScriptCommandAck.wire == 0x4402);
    CHECK(kSkillCooldown.wire == 0x4821);

    CHECK(kAuctionMyRegisterGoodListRequest.wire == 0xB80F);
    CHECK(kAuctionMyRegisterGoodListAck.wire == 0xB812);
    CHECK(kAuctionRegisterGoodRequest.wire == 0xB813);
    CHECK(kAuctionRegisterGoodAck.wire == 0xB816);
    CHECK(kAuctionMyStorageBoxRequest.wire == 0xB81B);
    CHECK(kAuctionMyStorageBoxAck.wire == 0xB81E);

    return FinishTests("TW2012OpcodeTests");
}
