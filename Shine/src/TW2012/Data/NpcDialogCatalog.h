#pragma once

#include "Common/Result.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Shine::TW2012::Data {

struct NpcDialogRecord {
    std::uint16_t id{};
    std::string dialog;
};

struct NpcDialogAction {
    std::string command;
    std::string argument;
};

class NpcDialogCatalog {
public:
    [[nodiscard]] static Result<NpcDialogCatalog> Load(const std::filesystem::path& path);
    [[nodiscard]] static NpcDialogCatalog BuildForTesting(std::vector<NpcDialogRecord> rows);

    [[nodiscard]] std::span<const NpcDialogRecord> rowsFor(std::uint16_t id) const noexcept;
    [[nodiscard]] bool hasServerAck(std::uint16_t id, std::uint8_t ack) const;
    [[nodiscard]] std::vector<NpcDialogAction> actionsFor(std::uint16_t id) const;
    [[nodiscard]] std::size_t rowCount() const noexcept { return rowCount_; }

private:
    static std::vector<NpcDialogAction> ParseActions(std::string_view dialog);
    std::unordered_map<std::uint16_t, std::vector<NpcDialogRecord>> byId_;
    std::size_t rowCount_{};
};

}
