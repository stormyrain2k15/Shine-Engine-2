#pragma once

#include "Common/Bytes.h"

#include <cstdint>

namespace Shine::Protocol {

struct Frame {
    std::uint16_t opcode{};
    ByteVector payload{};
};

}
