#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace Shine {
using Byte = std::uint8_t;
using ByteVector = std::vector<Byte>;
using ByteView = std::span<const Byte>;
using MutableByteView = std::span<Byte>;
}
