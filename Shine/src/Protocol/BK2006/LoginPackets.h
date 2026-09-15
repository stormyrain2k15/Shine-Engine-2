#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace Shine::Protocol::BK2006 {

inline constexpr std::size_t kLoginWorldUserIdWidth = 16;
inline constexpr std::size_t kLoginWorldPayloadSize = 18;

struct LoginWorldRequest {
    std::array<Byte, kLoginWorldUserIdWidth> userId{};
    std::uint16_t transferSlot{};
};

[[nodiscard]] inline Result<LoginWorldRequest> ParseLoginWorldRequest(ByteView payload) {
    if (payload.size() != kLoginWorldPayloadSize) {
        return Result<LoginWorldRequest>::Failure(
            "BK2006 LOGINWORLD payload must be exactly 18 bytes");
    }

    LoginWorldRequest request;
    std::copy_n(payload.begin(), request.userId.size(), request.userId.begin());
    request.transferSlot = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(payload[16]) |
        (static_cast<std::uint16_t>(payload[17]) << 8U));
    return Result<LoginWorldRequest>::Success(request);
}

}
