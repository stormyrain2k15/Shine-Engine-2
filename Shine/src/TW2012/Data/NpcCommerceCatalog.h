#pragma once

#include "Common/Result.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Shine::TW2012::Data {

struct NpcCommerceEntry {
    std::uint8_t slot{};
    std::uint16_t itemId{};
    std::uint32_t whoEquipMask{};
    std::uint16_t demandLevel{};
    std::string symbol;
};

struct NpcCommerceUnresolvedEntry {
    std::uint8_t tab{};
    std::uint8_t slot{};
    std::string symbol;
    std::string reason;
};

struct NpcCommerceTable {
    std::uint8_t tab{};
    std::vector<NpcCommerceEntry> entries;
};

struct NpcCommerceNpc {
    std::string name;
    std::vector<NpcCommerceTable> tables;
    std::vector<NpcCommerceUnresolvedEntry> unresolved;

    [[nodiscard]] std::size_t entryCount() const noexcept;
};

class NpcCommerceCatalog {
public:
    [[nodiscard]] static Result<NpcCommerceCatalog> Load(
        const std::filesystem::path& heroRoot);

    [[nodiscard]] static Result<NpcCommerceCatalog> BuildForTesting(
        std::unordered_map<std::string, std::vector<std::uint16_t>> itemIds,
        std::unordered_map<std::string, std::string> itemListText);

    [[nodiscard]] const NpcCommerceNpc* find(std::string_view npcName) const noexcept;
    [[nodiscard]] std::size_t npcCount() const noexcept { return byNpc_.size(); }
    [[nodiscard]] std::size_t entryCount() const noexcept { return entryCount_; }
    [[nodiscard]] std::size_t unresolvedCount() const noexcept { return unresolvedCount_; }

private:
    std::unordered_map<std::string, NpcCommerceNpc> byNpc_;
    std::size_t entryCount_{};
    std::size_t unresolvedCount_{};
};

}
