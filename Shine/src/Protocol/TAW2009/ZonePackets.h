#pragma once

#include <cstddef>
#include <cstdint>

namespace Shine::Protocol::TAW2009 {

inline constexpr std::uint16_t kMapLoginRequestWire = 0x1801;
inline constexpr std::uint16_t kMapLoginAckWire = 0x1802;
inline constexpr std::uint16_t kMapLoginCompleteWire = 0x1803;

inline constexpr std::size_t kMapLoginRequestPayloadSize = 18;
inline constexpr std::size_t kMapLoginAckPayloadSize = 238;
inline constexpr std::size_t kMapLoginCompletePayloadSize = 32;

}
