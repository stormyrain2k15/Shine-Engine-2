#pragma once

#include "Common/Result.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Shine::TW2012::Data {

enum class NpcReactionType : std::uint32_t {
    None = 0,
    Buy = 1,
};

struct NpcReactionRecord {
    NpcReactionType type{NpcReactionType::None};
    std::string mobIndex;
    std::uint32_t eCode{};
};

class NpcReactionCatalog {
public:
    [[nodiscard]] static Result<NpcReactionCatalog> Load(const std::filesystem::path& path);
    [[nodiscard]] static NpcReactionCatalog BuildForTesting(std::vector<NpcReactionRecord> rows);

    [[nodiscard]] std::size_t rowCount() const noexcept { return rows_.size(); }
    [[nodiscard]] const NpcReactionRecord* Find(
        NpcReactionType type, std::string_view mobIndex) const noexcept;

private:
    std::vector<NpcReactionRecord> rows_;
};

}
