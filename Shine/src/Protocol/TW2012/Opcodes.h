#pragma once

#include <cstdint>

namespace Shine::Protocol::TW2012 {

using Opcode = std::uint16_t;
using NormalizedOpcode = std::uint16_t;

enum class Evidence : std::uint8_t {
    Proven,
    StronglyImplied
};

struct OpcodeDef {
    NormalizedOpcode normalized{};
    Opcode wire{};
    Evidence evidence{Evidence::StronglyImplied};
};

constexpr Opcode ComposeWireOpcode(NormalizedOpcode normalized) noexcept {
    const auto department = static_cast<Opcode>((normalized >> 8U) & 0x3FU);
    const auto command = static_cast<Opcode>(normalized & 0x00FFU);
    return static_cast<Opcode>((department << 10U) | command);
}

constexpr OpcodeDef Define(NormalizedOpcode normalized, Evidence evidence = Evidence::Proven) noexcept {
    return OpcodeDef{normalized, ComposeWireOpcode(normalized), evidence};
}

inline constexpr OpcodeDef kSeedRequest             = Define(0x0206);
inline constexpr OpcodeDef kSeedAck                 = Define(0x0207);
inline constexpr OpcodeDef kGameTimeRequest         = Define(0x020D);
inline constexpr OpcodeDef kGameTimeAck             = Define(0x020E, Evidence::StronglyImplied);
inline constexpr OpcodeDef kVersionRequest          = Define(0x0301);
inline constexpr OpcodeDef kXTrapRequest            = Define(0x0304);
inline constexpr OpcodeDef kXTrapAck                = Define(0x0305);
inline constexpr OpcodeDef kLoginFailAck            = Define(0x0309);
inline constexpr OpcodeDef kLoginAck                = Define(0x030A);
inline constexpr OpcodeDef kWorldSelectRequest      = Define(0x030B);
inline constexpr OpcodeDef kWorldSelectAck          = Define(0x030C);
inline constexpr OpcodeDef kLoginWorldRequest       = Define(0x030F);
inline constexpr OpcodeDef kLoginWorldAck           = Define(0x0314);
inline constexpr OpcodeDef kWorldStatusRequest      = Define(0x031B);
inline constexpr OpcodeDef kWorldStatusAck          = Define(0x031C);
inline constexpr OpcodeDef kTwLoginRequest          = Define(0x033D);
inline constexpr OpcodeDef kTwPasswordCheckReq      = Define(0x033E);
inline constexpr OpcodeDef kTwPasswordCheckAck      = Define(0x033F);
inline constexpr OpcodeDef kTwIpBlockReq            = Define(0x0340);
inline constexpr OpcodeDef kTwIpBlockAck            = Define(0x0341);
inline constexpr OpcodeDef kCharacterLoginRequest   = Define(0x0401);
inline constexpr OpcodeDef kCharacterLoginFailAck   = Define(0x0402);
inline constexpr OpcodeDef kCharacterLoginAck       = Define(0x0403);
inline constexpr OpcodeDef kAvatarCreateRequest     = Define(0x0501);
inline constexpr OpcodeDef kAvatarCreateFailAck     = Define(0x0504);
inline constexpr OpcodeDef kAvatarCreateSuccessAck  = Define(0x0506);
inline constexpr OpcodeDef kMapLoginRequest         = Define(0x0601);
inline constexpr OpcodeDef kMapLoginAck             = Define(0x0602);
inline constexpr OpcodeDef kMapLoginComplete        = Define(0x0603);
inline constexpr OpcodeDef kMapLoginFailAck         = Define(0x0604);
inline constexpr OpcodeDef kMapLinkSame             = Define(0x0609);
inline constexpr OpcodeDef kMapMultiLink            = Define(0x061F);
inline constexpr OpcodeDef kMapMultiLinkSelectAck   = Define(0x0620);
inline constexpr OpcodeDef kBriefInfoRegenMob       = Define(0x0708);
inline constexpr OpcodeDef kBriefInfoMob            = Define(0x0709);
inline constexpr OpcodeDef kBriefInfoAbStateChange  = Define(0x0718);
inline constexpr OpcodeDef kBriefInfoAbStateChangeList = Define(0x0719);

inline constexpr OpcodeDef kNpcClick                = Define(0x080A);
inline constexpr OpcodeDef kNpcEndOfTrade           = Define(0x080B);
inline constexpr OpcodeDef kNpcMenuOpen             = Define(0x081C);
inline constexpr OpcodeDef kNpcMenuOpenAck          = Define(0x081D);
inline constexpr OpcodeDef kBattleTargetRequest     = Define(0x0901);
inline constexpr OpcodeDef kBattleTargetInfo        = Define(0x0902);
inline constexpr OpcodeDef kBattleAbStateSet            = Define(0x0927);
inline constexpr OpcodeDef kBattleAbStateReset          = Define(0x0928);
inline constexpr OpcodeDef kBattleAbStateInform         = Define(0x0929);
inline constexpr OpcodeDef kBattleAbStateInformNoEffect = Define(0x092A);
inline constexpr OpcodeDef kBattleSkillCastSuccessAck   = Define(0x0935);
inline constexpr OpcodeDef kBattleSkillObjectCastRequest = Define(0x0940);
inline constexpr OpcodeDef kBattleSkillFieldCastRequest  = Define(0x0941);
inline constexpr OpcodeDef kBattleSkillObjectHitStart    = Define(0x094E);
inline constexpr OpcodeDef kBattleSkillFieldHitStart     = Define(0x0950);
inline constexpr OpcodeDef kBattleSkillHitDamage         = Define(0x0952);
inline constexpr OpcodeDef kBattleSkillHitBlast          = Define(0x0957);

// Retail TW item state. 0x3001 is emitted in pairs around relocations: the
// first clears the source cell with an empty SHINE_ITEM_VAR_STRUCT sentinel,
// and the second paints the destination using itemId + raw attribute bytes.
inline constexpr OpcodeDef kItemCellChange           = Define(0x0C01); // wire 0x3001
inline constexpr OpcodeDef kItemBuyRequest           = Define(0x0C03); // wire 0x3003
inline constexpr OpcodeDef kItemBuyAck               = Define(0x0C04); // wire 0x3004
inline constexpr OpcodeDef kItemPickRequest          = Define(0x0C09); // wire 0x3009
inline constexpr OpcodeDef kItemPickAck              = Define(0x0C0A); // wire 0x300A
inline constexpr OpcodeDef kItemRelocateRequest      = Define(0x0C0B); // wire 0x300B
inline constexpr OpcodeDef kItemRelocateAck          = Define(0x0C0C); // wire 0x300C
inline constexpr OpcodeDef kItemEquipRequest         = Define(0x0C0F); // wire 0x300F
inline constexpr OpcodeDef kItemEquipAck             = Define(0x0C11); // wire 0x3011
inline constexpr OpcodeDef kItemUseRequest           = Define(0x0C15); // wire 0x3015
inline constexpr OpcodeDef kItemUseAck               = Define(0x0C16); // wire 0x3016
inline constexpr OpcodeDef kItemAutoArrangeRequest   = Define(0x0C4A); // wire 0x304A
inline constexpr OpcodeDef kItemAutoArrangeAck       = Define(0x0C4B); // wire 0x304B
inline constexpr OpcodeDef kItemAccountStorageClose  = Define(0x0C4D); // wire 0x304D

inline constexpr OpcodeDef kMenuServerMenuRequest   = Define(0x0F01);
inline constexpr OpcodeDef kMenuServerMenuAck       = Define(0x0F02);
inline constexpr OpcodeDef kMenuOpenStorage         = Define(0x0F08);
inline constexpr OpcodeDef kMenuShopTableWeapon     = Define(0x0F09);
inline constexpr OpcodeDef kMenuShopTableSkill      = Define(0x0F0A);
inline constexpr OpcodeDef kMenuShopTableItem       = Define(0x0F0B);
inline constexpr OpcodeDef kQuestScriptCommand      = Define(0x1101);
inline constexpr OpcodeDef kQuestScriptCommandAck   = Define(0x1102);
inline constexpr OpcodeDef kSkillCooldown           = Define(0x1221);
inline constexpr OpcodeDef kCharacterOptionShortcutSizeRequest   = Define(0x1C04);
inline constexpr OpcodeDef kCharacterOptionShortcutSizeAck       = Define(0x1C05);
inline constexpr OpcodeDef kCharacterOptionWindowPositionRequest = Define(0x1C0C);
inline constexpr OpcodeDef kCharacterOptionWindowPositionAck     = Define(0x1C0D);
inline constexpr OpcodeDef kCharacterOptionImproveGetShortcutData = Define(0x1C32);
inline constexpr OpcodeDef kCharacterOptionImproveGetKeymap       = Define(0x1C33);
inline constexpr OpcodeDef kCharacterOptionImproveGetGameOption   = Define(0x1C34);
inline constexpr OpcodeDef kAuctionMyRegisterGoodListRequest = Define(0x2E0F);
inline constexpr OpcodeDef kAuctionMyRegisterGoodListAck     = Define(0x2E12);
inline constexpr OpcodeDef kAuctionRegisterGoodRequest       = Define(0x2E13);
inline constexpr OpcodeDef kAuctionRegisterGoodAck           = Define(0x2E16);
inline constexpr OpcodeDef kAuctionMyStorageBoxRequest       = Define(0x2E1B);
inline constexpr OpcodeDef kAuctionMyStorageBoxAck           = Define(0x2E1E);
inline constexpr OpcodeDef kPostHandoffAuxRequest = Define(0x1F06);
inline constexpr OpcodeDef kPostHandoffAuxAck     = Define(0x1F07);
inline constexpr OpcodeDef kVersionAllowedAck       = Define(0x0303);

}
