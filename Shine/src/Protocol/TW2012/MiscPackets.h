#pragma once

#include "Common/Bytes.h"

#include <cstdint>

namespace Shine::Protocol::TW2012 {

inline ByteVector EncodeGameTimeAck(
    std::uint8_t hour,
    std::uint8_t minute,
    std::uint8_t second) {
    return ByteVector{hour, minute, second};
}

}
