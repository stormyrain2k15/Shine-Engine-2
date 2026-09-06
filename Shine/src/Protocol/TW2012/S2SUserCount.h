#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/TW2012/Opcodes.h"

#include <cstdint>

namespace Shine::Protocol::TW2012 {

inline constexpr OpcodeDef kS2SUserCountCommand = Define(0x0208);

struct S2SUserCount {
    std::uint16_t currentUsers{};
    std::uint16_t maxUsers{};
};

[[nodiscard]] inline Result<S2SUserCount> DecodeS2SUserCountCommand(ByteView payload) {
    if (payload.size() != 4) {
        return Result<S2SUserCount>::Failure(
            "NC_MISC_USER_COUNT_CMD payload must be exactly 4 bytes");
    }

    const auto currentUsers = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(payload[0]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(payload[1]) << 8U));
    const auto maxUsers = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(payload[2]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(payload[3]) << 8U));

    return Result<S2SUserCount>::Success(S2SUserCount{
        .currentUsers = currentUsers,
        .maxUsers = maxUsers,
    });
}

}
