#include "TW2012/Data/NpcDialogCatalog.h"

#include "TW2012/Data/ShnTable.h"

#include <charconv>
#include <limits>
#include <iterator>

namespace Shine::TW2012::Data {
namespace {

std::string_view Trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' ||
                              text.front() == '\r' || text.front() == '\n')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' ||
                              text.back() == '\r' || text.back() == '\n')) text.remove_suffix(1);
    return text;
}

}

NpcDialogCatalog NpcDialogCatalog::BuildForTesting(std::vector<NpcDialogRecord> rows) {
    NpcDialogCatalog catalog;
    catalog.rowCount_ = rows.size();
    for (auto& row : rows) catalog.byId_[row.id].push_back(std::move(row));
    return catalog;
}

Result<NpcDialogCatalog> NpcDialogCatalog::Load(const std::filesystem::path& path) {
    auto table = LoadShnTable(path);
    if (!table.ok()) return Result<NpcDialogCatalog>::Failure(table.error());
    if (!table.value().columnIndex("ID") || !table.value().columnIndex("Dialog")) {
        return Result<NpcDialogCatalog>::Failure("NpcDialogData.shn is missing ID/Dialog columns");
    }

    std::vector<NpcDialogRecord> rows;
    rows.reserve(table.value().rows().size());
    for (std::size_t row = 0; row < table.value().rows().size(); ++row) {
        auto id = table.value().unsignedAt(row, "ID");
        auto dialog = table.value().stringAt(row, "Dialog");
        if (!id.ok() || !dialog.ok()) {
            return Result<NpcDialogCatalog>::Failure(
                "NpcDialogData.shn row " + std::to_string(row) + " cannot read ID/Dialog");
        }
        if (id.value() > std::numeric_limits<std::uint16_t>::max()) {
            return Result<NpcDialogCatalog>::Failure(
                "NpcDialogData.shn row " + std::to_string(row) + " ID exceeds uint16");
        }
        rows.push_back(NpcDialogRecord{
            static_cast<std::uint16_t>(id.value()), std::string(dialog.value())});
    }
    return Result<NpcDialogCatalog>::Success(BuildForTesting(std::move(rows)));
}

std::span<const NpcDialogRecord> NpcDialogCatalog::rowsFor(std::uint16_t id) const noexcept {
    const auto found = byId_.find(id);
    if (found == byId_.end()) return {};
    return found->second;
}

std::vector<NpcDialogAction> NpcDialogCatalog::ParseActions(std::string_view dialog) {
    std::vector<NpcDialogAction> actions;
    std::size_t position = 0;
    while (position < dialog.size()) {
        const auto open = dialog.find('[', position);
        if (open == std::string_view::npos) break;
        const auto close = dialog.find(']', open + 1U);
        if (close == std::string_view::npos) break;
        auto token = Trim(dialog.substr(open + 1U, close - open - 1U));
        const auto space = token.find_first_of(" \t");
        auto command = space == std::string_view::npos ? token : token.substr(0, space);
        auto argument = space == std::string_view::npos ? std::string_view{} : Trim(token.substr(space + 1U));
        if (!command.empty()) {
            actions.push_back(NpcDialogAction{std::string(command), std::string(argument)});
        }
        position = close + 1U;
    }
    return actions;
}

bool NpcDialogCatalog::hasServerAck(std::uint16_t id, std::uint8_t ack) const {
    for (const auto& row : rowsFor(id)) {
        const auto actions = ParseActions(row.dialog);
        for (const auto& action : actions) {
            if (action.command != "server_ack") continue;
            unsigned value = 0;
            const auto begin = action.argument.data();
            const auto end = begin + action.argument.size();
            const auto parsed = std::from_chars(begin, end, value);
            if (parsed.ec == std::errc{} && parsed.ptr == end && value == ack) return true;
        }
    }
    return false;
}

std::vector<NpcDialogAction> NpcDialogCatalog::actionsFor(std::uint16_t id) const {
    std::vector<NpcDialogAction> actions;
    for (const auto& row : rowsFor(id)) {
        auto parsed = ParseActions(row.dialog);
        actions.insert(actions.end(),
                       std::make_move_iterator(parsed.begin()),
                       std::make_move_iterator(parsed.end()));
    }
    return actions;
}

}
