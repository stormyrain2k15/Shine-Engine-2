#include "TW2012/Data/NpcCommerceCatalog.h"

#include "TW2012/Data/ShnTable.h"
#include "TW2012/Data/WorldText.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <fstream>
#include <limits>
#include <optional>
#include <set>
#include <sstream>
#include <system_error>

namespace Shine::TW2012::Data {
namespace {

struct ItemCandidate {
    std::uint16_t id{};
    std::uint32_t whoEquipMask{};
    std::uint16_t demandLevel{};
};

using ItemIndex = std::unordered_map<std::string, std::vector<ItemCandidate>>;

Result<std::uint8_t> ParseTabIndex(std::string_view name) {
    if (!name.starts_with("Tab") || name.size() <= 3U) {
        return Result<std::uint8_t>::Failure(
            "NPCItemList table name is not TabNN: " + std::string(name));
    }
    unsigned value = 0;
    const auto text = name.substr(3U);
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() ||
        value > std::numeric_limits<std::uint8_t>::max()) {
        return Result<std::uint8_t>::Failure(
            "NPCItemList table index is invalid: " + std::string(name));
    }
    return Result<std::uint8_t>::Success(static_cast<std::uint8_t>(value));
}

ItemIndex BuildTestIndex(
    const std::unordered_map<std::string, std::vector<std::uint16_t>>& itemIds) {
    ItemIndex index;
    index.reserve(itemIds.size());
    for (const auto& [name, ids] : itemIds) {
        auto& output = index[name];
        output.reserve(ids.size());
        for (const auto id : ids) output.push_back(ItemCandidate{id, 0U, 0U});
    }
    return index;
}

Result<ItemIndex> BuildItemIndex(const ShnTable& itemInfo) {
    if (!itemInfo.columnIndex("ID") || !itemInfo.columnIndex("InxName")) {
        return Result<ItemIndex>::Failure("ItemInfo.shn is missing ID/InxName columns");
    }

    const bool hasWhoEquip = itemInfo.columnIndex("WhoEquip").has_value();
    const bool hasDemandLv = itemInfo.columnIndex("DemandLv").has_value();
    ItemIndex index;
    index.reserve(itemInfo.rows().size());

    for (std::size_t row = 0; row < itemInfo.rows().size(); ++row) {
        auto id = itemInfo.unsignedAt(row, "ID");
        auto name = itemInfo.stringAt(row, "InxName");
        if (!id.ok() || !name.ok() || id.value() > std::numeric_limits<std::uint16_t>::max()) {
            return Result<ItemIndex>::Failure(
                "ItemInfo.shn row " + std::to_string(row) + " has invalid ID/InxName");
        }

        std::uint32_t whoEquip = 0U;
        if (hasWhoEquip) {
            auto value = itemInfo.unsignedAt(row, "WhoEquip");
            if (!value.ok() || value.value() > std::numeric_limits<std::uint32_t>::max()) {
                return Result<ItemIndex>::Failure(
                    "ItemInfo.shn row " + std::to_string(row) + " has invalid WhoEquip");
            }
            whoEquip = static_cast<std::uint32_t>(value.value());
        }

        std::uint16_t demandLevel = 0U;
        if (hasDemandLv) {
            auto value = itemInfo.unsignedAt(row, "DemandLv");
            if (!value.ok() || value.value() > std::numeric_limits<std::uint16_t>::max()) {
                return Result<ItemIndex>::Failure(
                    "ItemInfo.shn row " + std::to_string(row) + " has invalid DemandLv");
            }
            demandLevel = static_cast<std::uint16_t>(value.value());
        }

        auto& candidates = index[std::string(name.value())];
        const ItemCandidate candidate{
            static_cast<std::uint16_t>(id.value()), whoEquip, demandLevel};
        const auto duplicate = std::find_if(
            candidates.begin(), candidates.end(), [&](const ItemCandidate& existing) {
                return existing.id == candidate.id;
            });
        if (duplicate == candidates.end()) candidates.push_back(candidate);
    }
    return Result<ItemIndex>::Success(std::move(index));
}

Result<NpcCommerceNpc> ParseNpcList(
    std::string npcName,
    std::string_view text,
    const ItemIndex& itemIndex) {
    auto document = ParseWorldText(text);
    if (!document.ok()) {
        return Result<NpcCommerceNpc>::Failure(
            "NPCItemList/" + npcName + ".txt: " + document.error());
    }

    NpcCommerceNpc npc;
    npc.name = std::move(npcName);
    std::set<unsigned> seenTabs;

    for (const auto& table : document.value().tables()) {
        if (!table.name.starts_with("Tab")) continue;
        auto tab = ParseTabIndex(table.name);
        if (!tab.ok()) return Result<NpcCommerceNpc>::Failure(tab.error());
        if (!seenTabs.insert(tab.value()).second) {
            return Result<NpcCommerceNpc>::Failure(
                "NPCItemList/" + npc.name + ".txt contains duplicate " + table.name);
        }

        std::array<std::optional<std::size_t>, 6> columns{};
        for (std::size_t column = 0; column < columns.size(); ++column) {
            char name[9]{};
            std::snprintf(name, sizeof(name), "Column%02u", static_cast<unsigned>(column));
            columns[column] = table.columnIndex(name);
            if (!columns[column]) {
                return Result<NpcCommerceNpc>::Failure(
                    "NPCItemList/" + npc.name + ".txt " + table.name +
                    " is missing " + name);
            }
        }

        NpcCommerceTable output;
        output.tab = tab.value();
        std::size_t slotCounter = 0U;
        for (const auto& row : table.rows) {
            for (std::size_t column = 0; column < columns.size(); ++column) {
                // The original Zone keeps this counter wider but copies only
                // its low byte into MENUITEM::slot. Large tables therefore wrap
                // modulo 256 rather than failing to load.
                const auto slot = static_cast<std::uint8_t>(slotCounter++ & 0xFFU);
                if (*columns[column] >= row.values.size()) {
                    return Result<NpcCommerceNpc>::Failure(
                        "NPCItemList/" + npc.name + ".txt " + table.name +
                        " row is shorter than its declared columns");
                }

                const auto& symbol = row.values[*columns[column]];
                if (symbol.empty() || symbol == "-") continue;

                const auto found = itemIndex.find(symbol);
                if (found == itemIndex.end() || found->second.empty()) {
                    npc.unresolved.push_back(NpcCommerceUnresolvedEntry{
                        output.tab, slot, symbol, "ItemInfo.shn symbol not found"});
                    continue;
                }
                if (found->second.size() != 1U) {
                    npc.unresolved.push_back(NpcCommerceUnresolvedEntry{
                        output.tab, slot, symbol, "ItemInfo.shn symbol resolves to multiple IDs"});
                    continue;
                }
                const auto& item = found->second.front();
                output.entries.push_back(NpcCommerceEntry{
                    slot, item.id, item.whoEquipMask, item.demandLevel, symbol});
            }
        }
        npc.tables.push_back(std::move(output));
    }

    std::sort(npc.tables.begin(), npc.tables.end(), [](const auto& a, const auto& b) {
        return a.tab < b.tab;
    });
    return Result<NpcCommerceNpc>::Success(std::move(npc));
}

struct BuiltCommerce {
    std::unordered_map<std::string, NpcCommerceNpc> byNpc;
    std::size_t entryCount{};
    std::size_t unresolvedCount{};
};

Result<BuiltCommerce> BuildCommerce(
    const ItemIndex& itemIndex,
    std::unordered_map<std::string, std::string> itemListText) {
    BuiltCommerce built;
    for (auto& [npcName, text] : itemListText) {
        auto parsed = ParseNpcList(npcName, text, itemIndex);
        if (!parsed.ok()) return Result<BuiltCommerce>::Failure(parsed.error());
        built.entryCount += parsed.value().entryCount();
        built.unresolvedCount += parsed.value().unresolved.size();
        built.byNpc.emplace(npcName, std::move(parsed).value());
    }
    return Result<BuiltCommerce>::Success(std::move(built));
}


}

std::size_t NpcCommerceNpc::entryCount() const noexcept {
    std::size_t count = 0U;
    for (const auto& table : tables) count += table.entries.size();
    return count;
}

Result<NpcCommerceCatalog> NpcCommerceCatalog::BuildForTesting(
    std::unordered_map<std::string, std::vector<std::uint16_t>> itemIds,
    std::unordered_map<std::string, std::string> itemListText) {
    auto built = BuildCommerce(BuildTestIndex(itemIds), std::move(itemListText));
    if (!built.ok()) return Result<NpcCommerceCatalog>::Failure(built.error());
    NpcCommerceCatalog catalog;
    catalog.byNpc_ = std::move(built.value().byNpc);
    catalog.entryCount_ = built.value().entryCount;
    catalog.unresolvedCount_ = built.value().unresolvedCount;
    return Result<NpcCommerceCatalog>::Success(std::move(catalog));
}

Result<NpcCommerceCatalog> NpcCommerceCatalog::Load(const std::filesystem::path& heroRoot) {
    auto itemInfo = LoadShnTable(heroRoot / "ItemInfo.shn");
    if (!itemInfo.ok()) return Result<NpcCommerceCatalog>::Failure(itemInfo.error());
    auto itemIndex = BuildItemIndex(itemInfo.value());
    if (!itemIndex.ok()) return Result<NpcCommerceCatalog>::Failure(itemIndex.error());

    const auto root = heroRoot / "NPCItemList";
    std::error_code error;
    if (!std::filesystem::exists(root, error) || error) {
        return Result<NpcCommerceCatalog>::Failure(
            "NPCItemList directory is unavailable: " + root.string());
    }

    std::unordered_map<std::string, std::string> itemListText;
    for (std::filesystem::directory_iterator it(root, error), end;
         !error && it != end; it.increment(error)) {
        if (!it->is_regular_file() || it->path().extension() != ".txt") continue;
        std::ifstream input(it->path(), std::ios::binary);
        if (!input) {
            return Result<NpcCommerceCatalog>::Failure(
                "cannot open NPCItemList file: " + it->path().string());
        }
        std::ostringstream text;
        text << input.rdbuf();
        itemListText.emplace(it->path().stem().string(), text.str());
    }
    if (error) {
        return Result<NpcCommerceCatalog>::Failure(
            "cannot enumerate NPCItemList directory: " + error.message());
    }

    auto built = BuildCommerce(itemIndex.value(), std::move(itemListText));
    if (!built.ok()) return Result<NpcCommerceCatalog>::Failure(built.error());
    NpcCommerceCatalog catalog;
    catalog.byNpc_ = std::move(built.value().byNpc);
    catalog.entryCount_ = built.value().entryCount;
    catalog.unresolvedCount_ = built.value().unresolvedCount;
    return Result<NpcCommerceCatalog>::Success(std::move(catalog));
}

const NpcCommerceNpc* NpcCommerceCatalog::find(std::string_view npcName) const noexcept {
    const auto found = byNpc_.find(std::string(npcName));
    return found == byNpc_.end() ? nullptr : &found->second;
}

}
