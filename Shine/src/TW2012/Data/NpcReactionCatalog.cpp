#include "TW2012/Data/NpcReactionCatalog.h"

#include "TW2012/Data/ShnTable.h"

#include <limits>
#include <utility>

namespace Shine::TW2012::Data {

NpcReactionCatalog NpcReactionCatalog::BuildForTesting(std::vector<NpcReactionRecord> rows) {
    NpcReactionCatalog catalog;
    catalog.rows_ = std::move(rows);
    return catalog;
}

Result<NpcReactionCatalog> NpcReactionCatalog::Load(const std::filesystem::path& path) {
    auto table = LoadShnTable(path);
    if (!table.ok()) return Result<NpcReactionCatalog>::Failure(table.error());
    if (!table.value().columnIndex("RAType") ||
        !table.value().columnIndex("MobInx") ||
        !table.value().columnIndex("Ecode")) {
        return Result<NpcReactionCatalog>::Failure(
            "ReactionType.shn is missing RAType/MobInx/Ecode columns");
    }

    std::vector<NpcReactionRecord> rows;
    rows.reserve(table.value().rows().size());
    for (std::size_t row = 0; row < table.value().rows().size(); ++row) {
        auto type = table.value().unsignedAt(row, "RAType");
        auto mobIndex = table.value().stringAt(row, "MobInx");
        auto eCode = table.value().unsignedAt(row, "Ecode");
        if (!type.ok() || !mobIndex.ok() || !eCode.ok()) {
            return Result<NpcReactionCatalog>::Failure(
                "ReactionType.shn row " + std::to_string(row) + " cannot read native columns");
        }
        if (type.value() >= 2U) {
            return Result<NpcReactionCatalog>::Failure(
                "ReactionType.shn row " + std::to_string(row) + " RAType exceeds MAX_REACTIONTYPEENUM");
        }
        if (mobIndex.value().size() > 32U) {
            return Result<NpcReactionCatalog>::Failure(
                "ReactionType.shn row " + std::to_string(row) + " MobInx exceeds Name8 width");
        }
        if (eCode.value() > std::numeric_limits<std::uint32_t>::max()) {
            return Result<NpcReactionCatalog>::Failure(
                "ReactionType.shn row " + std::to_string(row) + " Ecode exceeds uint32");
        }
        rows.push_back(NpcReactionRecord{
            static_cast<NpcReactionType>(type.value()),
            std::string(mobIndex.value()),
            static_cast<std::uint32_t>(eCode.value()),
        });
    }
    return Result<NpcReactionCatalog>::Success(BuildForTesting(std::move(rows)));
}

const NpcReactionRecord* NpcReactionCatalog::Find(
    NpcReactionType type, std::string_view mobIndex) const noexcept {
    for (const auto& row : rows_) {
        if (row.type == type && row.mobIndex == mobIndex) return &row;
    }
    return nullptr;
}

}
