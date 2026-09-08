#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <cstdint>
#include <optional>
#include <string>

namespace Shine::TW2012::Zone {

struct PendingNpcInteraction {
    std::uint16_t handle{};
    std::uint16_t mobId{};
    std::string sourceName;
    std::string role;
    std::string roleArgument;
};

class NpcInteractionState {
public:
    void Begin(PendingNpcInteraction interaction);
    void Clear() noexcept;

    [[nodiscard]] const PendingNpcInteraction* pending() const noexcept;
    [[nodiscard]] Result<PendingNpcInteraction> ConsumeMenuAck(ByteView payload);

private:
    std::optional<PendingNpcInteraction> pending_;
};

}
