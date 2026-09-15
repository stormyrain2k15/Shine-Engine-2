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

// The recovered emulator stores packet types as 0xDDCC where DD is the
// department and CC is the command. The retail wire packs the department
// into the high six bits of a 16-bit value, leaving ten command bits.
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
inline constexpr OpcodeDef kTimeFromWorld           = Define(0x0221); // wire 0x0821, WorldManager -> Zone
inline constexpr OpcodeDef kServerTimeNotify        = Define(0x0249); // wire 0x0849, Zone -> client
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
inline constexpr OpcodeDef kMapLinkSame             = Define(0x0609); // wire 0x1809
inline constexpr OpcodeDef kMapMultiLink            = Define(0x061F); // wire 0x181F, server list/client selection
inline constexpr OpcodeDef kMapMultiLinkSelectAck   = Define(0x0620); // wire 0x1820
inline constexpr OpcodeDef kBriefInfoRegenMob       = Define(0x0708);
inline constexpr OpcodeDef kBriefInfoMob            = Define(0x0709);
inline constexpr OpcodeDef kBriefInfoAbStateChange  = Define(0x0718); // wire 0x1C18
inline constexpr OpcodeDef kBriefInfoAbStateChangeList = Define(0x0719); // wire 0x1C19

// Retail TW2012 Zone interaction traffic recovered from the original Zone.
inline constexpr OpcodeDef kNpcClick                = Define(0x080A); // wire 0x200A
inline constexpr OpcodeDef kNpcEndOfTrade           = Define(0x080B); // wire 0x200B
inline constexpr OpcodeDef kNpcMenuOpen             = Define(0x081C); // wire 0x201C, server -> client
inline constexpr OpcodeDef kNpcMenuOpenAck          = Define(0x081D); // wire 0x201D, client -> server
inline constexpr OpcodeDef kBattleTargetRequest     = Define(0x0901); // wire 0x2401
inline constexpr OpcodeDef kBattleTargetInfo        = Define(0x0902); // wire 0x2402

// Long retail gameplay capture: AbState updates are part of the normal combat
// transaction lane. Karen and the Warlock cast stream both exercise these.
inline constexpr OpcodeDef kBattleAbStateSet            = Define(0x0927); // wire 0x2427
inline constexpr OpcodeDef kBattleAbStateReset          = Define(0x0928); // wire 0x2428
inline constexpr OpcodeDef kBattleAbStateInform         = Define(0x0929); // wire 0x2429
inline constexpr OpcodeDef kBattleAbStateInformNoEffect = Define(0x092A); // wire 0x242A
inline constexpr OpcodeDef kBattleSkillCastSuccessAck   = Define(0x0935); // wire 0x2435
inline constexpr OpcodeDef kBattleSkillObjectCastRequest = Define(0x0940); // wire 0x2440
inline constexpr OpcodeDef kBattleSkillFieldCastRequest  = Define(0x0941); // wire 0x2441
inline constexpr OpcodeDef kBattleSkillObjectHitStart    = Define(0x094E); // wire 0x244E
inline constexpr OpcodeDef kBattleSkillFieldHitStart     = Define(0x0950); // wire 0x2450
inline constexpr OpcodeDef kBattleSkillHitDamage         = Define(0x0952); // wire 0x2452
inline constexpr OpcodeDef kBattleSkillHitBlast          = Define(0x0957); // wire 0x2457

// Long retail gameplay capture: inventory/shop interaction lane.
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

// Generic server-menu UI used by ordinary Gate confirmation prompts.
inline constexpr OpcodeDef kMenuServerMenuRequest   = Define(0x0F01); // wire 0x3C01, server -> client
inline constexpr OpcodeDef kMenuServerMenuAck       = Define(0x0F02); // wire 0x3C02, client -> server
inline constexpr OpcodeDef kMenuOpenStorage         = Define(0x0F08); // wire 0x3C08

// CN2012 PROTO_NC_MENU_SHOPOPENTABLE_CMD variants. These carry the
// NPCItemList-derived slot/item table used by the SweetAlliance shop UI.
inline constexpr OpcodeDef kMenuShopTableWeapon     = Define(0x0F09); // wire 0x3C09
inline constexpr OpcodeDef kMenuShopTableSkill      = Define(0x0F0A); // wire 0x3C0A
inline constexpr OpcodeDef kMenuShopTableItem       = Define(0x0F0B); // wire 0x3C0B

// Quest script command pair observed in the long retail run.
inline constexpr OpcodeDef kQuestScriptCommand      = Define(0x1101); // wire 0x4401
inline constexpr OpcodeDef kQuestScriptCommandAck   = Define(0x1102); // wire 0x4402

// Skill department cooldown update observed after successful casts.
inline constexpr OpcodeDef kSkillCooldown           = Define(0x1221); // wire 0x4821

// Base-engine WorldManager character-option traffic. These request/ACK pairs
// survive across the older Bright Kingdom line and later retail builds.
inline constexpr OpcodeDef kCharacterOptionShortcutDataRequest    = Define(0x1C02); // wire 0x7002
inline constexpr OpcodeDef kCharacterOptionShortcutDataAck        = Define(0x1C03); // wire 0x7003
inline constexpr OpcodeDef kCharacterOptionShortcutSizeRequest    = Define(0x1C04); // wire 0x7004
inline constexpr OpcodeDef kCharacterOptionShortcutSizeAck        = Define(0x1C05); // wire 0x7005
inline constexpr OpcodeDef kCharacterOptionGameRequest            = Define(0x1C0A); // wire 0x700A
inline constexpr OpcodeDef kCharacterOptionGameAck                = Define(0x1C0B); // wire 0x700B
inline constexpr OpcodeDef kCharacterOptionWindowPositionRequest  = Define(0x1C0C); // wire 0x700C
inline constexpr OpcodeDef kCharacterOptionWindowPositionAck      = Define(0x1C0D); // wire 0x700D
inline constexpr OpcodeDef kCharacterOptionKeyMappingRequest      = Define(0x1C0E); // wire 0x700E
inline constexpr OpcodeDef kCharacterOptionKeyMappingAck          = Define(0x1C0F); // wire 0x700F
inline constexpr OpcodeDef kCharacterOptionImproveGetShortcutData = Define(0x1C32);
inline constexpr OpcodeDef kCharacterOptionImproveGetKeymap       = Define(0x1C33);
inline constexpr OpcodeDef kCharacterOptionImproveGetGameOption   = Define(0x1C34);

// Auction transaction subset exercised by the long retail run.
inline constexpr OpcodeDef kAuctionMyRegisterGoodListRequest = Define(0x2E0F); // wire 0xB80F
inline constexpr OpcodeDef kAuctionMyRegisterGoodListAck     = Define(0x2E12); // wire 0xB812
inline constexpr OpcodeDef kAuctionRegisterGoodRequest       = Define(0x2E13); // wire 0xB813
inline constexpr OpcodeDef kAuctionRegisterGoodAck           = Define(0x2E16); // wire 0xB816
inline constexpr OpcodeDef kAuctionMyStorageBoxRequest       = Define(0x2E1B); // wire 0xB81B
inline constexpr OpcodeDef kAuctionMyStorageBoxAck           = Define(0x2E1E); // wire 0xB81E

// 0x7C06/0x7C07 are retail-confirmed post-handoff request/response opcodes;
// their higher-level semantic name is not yet proven.
inline constexpr OpcodeDef kPostHandoffAuxRequest = Define(0x1F06);
inline constexpr OpcodeDef kPostHandoffAuxAck     = Define(0x1F07);

// The compiled TW2012 Login build uses the legacy 0x0301 request / 0x0303
// allowed-ACK pair. Do not replace this with the later generic USER 0x0367 ACK.
inline constexpr OpcodeDef kVersionAllowedAck       = Define(0x0303);

}
