#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace Shine::Protocol::BK2006 {

inline constexpr std::uint16_t kLoginRequestWire = 0x0C06;
inline constexpr std::size_t kLoginFieldWidth = 16;
inline constexpr std::size_t kLoginPayloadSize = kLoginFieldWidth * 2;
inline constexpr std::size_t kLoginWorldUserIdWidth = 16;
inline constexpr std::size_t kLoginWorldPayloadSize = 18;

struct LoginRequest {
    std::string username;
    std::string password;
};

struct LoginWorldRequest {
    std::array<Byte, kLoginWorldUserIdWidth> userId{};
    std::uint16_t transferSlot{};
};

[[nodiscard]] inline std::string ReadFixedAscii(
    ByteView payload,
    std::size_t offset,
    std::size_t width) {
    std::string value;
    value.reserve(width);
    for (std::size_t i = 0; i < width; ++i) {
        value.push_back(static_cast<char>(payload[offset + i]));
    }
    while (!value.empty() && value.back() == '\0') value.pop_back();
    return value;
}

[[nodiscard]] inline Result<LoginRequest> ParseLoginRequest(ByteView payload) {
    if (payload.size() != kLoginPayloadSize) {
        return Result<LoginRequest>::Failure(
            "BK2006 LOGIN payload must be exactly 32 bytes");
    }

    return Result<LoginRequest>::Success(LoginRequest{
        .username = ReadFixedAscii(payload, 0, kLoginFieldWidth),
        .password = ReadFixedAscii(payload, kLoginFieldWidth, kLoginFieldWidth),
    });
}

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
