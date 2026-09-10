#pragma once

#include "Protocol/Frame.h"
#include "TW2012/Data/NpcReactionCatalog.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Shine::TW2012::Zone {

class NpcReactionState {
public:
    void Arm(std::uint16_t npcHandle, std::string_view mobIndex);
    void Clear() noexcept;

    [[nodiscard]] bool armed() const noexcept { return armed_.has_value(); }
    [[nodiscard]] std::optional<Protocol::Frame> Complete(
        Data::NpcReactionType type,
        const Data::NpcReactionCatalog& catalog);

private:
    struct ArmedReaction {
        std::uint16_t npcHandle{};
        std::string mobIndex;
    };

    std::optional<ArmedReaction> armed_;
};

}
