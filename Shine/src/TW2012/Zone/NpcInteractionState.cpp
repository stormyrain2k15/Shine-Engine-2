#include "TW2012/Zone/NpcInteractionState.h"

#include "Protocol/TW2012/NpcMenuPackets.h"

#include <utility>

namespace Shine::TW2012::Zone {

void NpcInteractionState::Begin(PendingNpcInteraction interaction) {
    pending_ = std::move(interaction);
}

void NpcInteractionState::Clear() noexcept {
    pending_.reset();
}

const PendingNpcInteraction* NpcInteractionState::pending() const noexcept {
    return pending_ ? &*pending_ : nullptr;
}

Result<PendingNpcInteraction> NpcInteractionState::ConsumeMenuAck(ByteView payload) {
    if (!pending_) {
        return Result<PendingNpcInteraction>::Failure(
            "TW2012 NPCMENUOPEN_ACK received without a pending NPC interaction");
    }
    auto ack = Protocol::TW2012::ParseNpcMenuOpenAck(payload);
    if (!ack.ok()) return Result<PendingNpcInteraction>::Failure(ack.error());
    if (ack.value() != 1U) {
        return Result<PendingNpcInteraction>::Failure(
            "TW2012 NPCMENUOPEN_ACK must contain server_ack value 1");
    }

    auto interaction = std::move(*pending_);
    pending_.reset();
    return Result<PendingNpcInteraction>::Success(std::move(interaction));
}

}
