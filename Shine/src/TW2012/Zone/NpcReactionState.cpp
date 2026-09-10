#include "TW2012/Zone/NpcReactionState.h"

#include "Protocol/TW2012/NpcActionPackets.h"

namespace Shine::TW2012::Zone {

void NpcReactionState::Arm(std::uint16_t npcHandle, std::string_view mobIndex) {
    armed_ = ArmedReaction{npcHandle, std::string(mobIndex)};
}

void NpcReactionState::Clear() noexcept {
    armed_.reset();
}

std::optional<Protocol::Frame> NpcReactionState::Complete(
    Data::NpcReactionType type,
    const Data::NpcReactionCatalog& catalog) {
    if (!armed_) return std::nullopt;

    const auto* row = catalog.Find(type, armed_->mobIndex);
    if (!row) return std::nullopt;

    const auto command = Protocol::TW2012::NpcActionCommand{
        static_cast<std::uint8_t>(type),
        armed_->npcHandle,
        row->eCode,
    };
    auto frame = Protocol::TW2012::BuildNpcActionFrame(command);
    armed_.reset();
    return frame;
}

}
