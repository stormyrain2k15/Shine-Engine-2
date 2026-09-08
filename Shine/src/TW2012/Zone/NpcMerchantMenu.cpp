#include "TW2012/Zone/NpcMerchantMenu.h"

#include "Protocol/TW2012/NpcMenuPackets.h"

#include <vector>

namespace Shine::TW2012::Zone {
namespace {

Result<Protocol::TW2012::NpcShopKind> ShopKind(std::string_view argument) {
    using Protocol::TW2012::NpcShopKind;
    if (argument == "Weapon") return Result<NpcShopKind>::Success(NpcShopKind::Weapon);
    if (argument == "Skill") return Result<NpcShopKind>::Success(NpcShopKind::Skill);
    if (argument == "Item") return Result<NpcShopKind>::Success(NpcShopKind::Item);
    return Result<NpcShopKind>::Failure(
        "TW2012 Merchant role argument is not Weapon/Skill/Item: " + std::string(argument));
}

}

Result<Protocol::Frame> BuildNpcMerchantMenuFrame(
    const PendingNpcInteraction& interaction,
    const Data::NpcCommerceNpc& npc) {
    if (interaction.role != "Merchant") {
        return Result<Protocol::Frame>::Failure(
            "TW2012 NPC role is not Merchant: " + interaction.role);
    }
    if (npc.name != interaction.sourceName) {
        return Result<Protocol::Frame>::Failure(
            "NPCItemList does not match retained NPC: " + interaction.sourceName);
    }

    auto kind = ShopKind(interaction.roleArgument);
    if (!kind.ok()) return Result<Protocol::Frame>::Failure(kind.error());

    std::vector<Protocol::TW2012::NpcShopMenuEntry> entries;
    entries.reserve(npc.entryCount());
    for (const auto& table : npc.tables) {
        for (const auto& entry : table.entries) {
            entries.push_back(Protocol::TW2012::NpcShopMenuEntry{entry.slot, entry.itemId});
        }
    }

    return Protocol::TW2012::BuildNpcShopTableFrame(
        kind.value(), interaction.handle, entries);
}

}
