#pragma once

#include "Common/Bytes.h"
#include "Protocol/Frame.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace Shine::Protocol::TW2012 {

std::string FormatS2SRawChunkTrace(
    std::string_view channel,
    std::uint64_t connectionId,
    ByteView raw);

std::string FormatS2SFrameTrace(
    std::string_view channel,
    std::uint64_t connectionId,
    const Frame& frame,
    ByteView rawFrame);

}
