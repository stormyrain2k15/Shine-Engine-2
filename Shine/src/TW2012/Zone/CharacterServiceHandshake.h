#pragma once

#include "Common/Result.h"
#include "Protocol/Frame.h"

#include <cstdint>
#include <optional>

namespace Shine::TW2012::Zone {

class CharacterServiceHandshake {
public:
    CharacterServiceHandshake(std::uint8_t worldId, std::uint8_t zoneId) noexcept;

    [[nodiscard]] bool ready() const noexcept;
    [[nodiscard]] Result<std::optional<Protocol::Frame>> OnFrame(
        const Protocol::Frame& frame);

private:
    enum class State {
        AwaitReady,
        AwaitAck,
        Ready,
    };

    std::uint8_t worldId_{};
    std::uint8_t zoneId_{};
    State state_{State::AwaitReady};
};

}
