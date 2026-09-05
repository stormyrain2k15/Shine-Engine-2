#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/TW2012InboundFrameStream.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace Shine::TW2012::Zone {

struct PlayerSessionUpdate {
    ByteVector outboundBytes;
    std::vector<Protocol::Frame> frames;
};

class PlayerSession {
public:
    explicit PlayerSession(std::uint16_t seedPosition);

    [[nodiscard]] Result<ByteVector> Start();
    [[nodiscard]] Result<PlayerSessionUpdate> Push(ByteView bytes);
    [[nodiscard]] bool seeded() const noexcept { return inbound_.has_value(); }
    [[nodiscard]] std::uint16_t seedPosition() const noexcept { return seedPosition_; }

private:
    std::uint16_t seedPosition_{};
    std::optional<Protocol::TW2012::TW2012InboundFrameStream> inbound_;
};

}
