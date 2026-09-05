#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/XorCipher.h"

#include <cstdint>
#include <vector>

namespace Shine::Protocol::TW2012 {

class TW2012InboundFrameStream {
public:
    explicit TW2012InboundFrameStream(std::uint16_t initialPosition);

    [[nodiscard]] Result<std::vector<Protocol::Frame>> Push(ByteView bytes);

private:
    ByteVector buffer_;
    XorCipher cipher_;
};

}
