#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"

#include <cstddef>
#include <string>

namespace Shine::Protocol {

enum class FrameProbeStatus {
    NeedMore,
    Ready,
    Invalid
};

struct FrameProbe {
    FrameProbeStatus status{FrameProbeStatus::NeedMore};
    std::size_t prefixBytes{};
    std::size_t bodyBytes{};
    std::size_t totalBytes{};
    std::string error{};
};

[[nodiscard]] FrameProbe ProbeFrame(ByteView bytes);
[[nodiscard]] Result<Frame> DecodeFrame(ByteView encoded);
[[nodiscard]] Result<ByteVector> EncodeFrame(const Frame& frame);

}
