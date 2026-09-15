#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace Shine::Protocol::Shine2005 {

inline constexpr std::uint16_t kLoginRequestWire = 0x0C04;
inline constexpr std::uint16_t kLoginFailAckWire = 0x0C07;
inline constexpr std::uint16_t kLoginAckWire = 0x0C08;
inline constexpr std::uint16_t kWorldSelectRequestWire = 0x0C09;
inline constexpr std::uint16_t kWorldSelectAckWire = 0x0C0A;
inline constexpr std::uint16_t kLoginWorldRequestWire = 0x0C0D;
inline constexpr std::uint16_t kLoginWorldAckWire = 0x0C12;
inline constexpr std::uint16_t kLoginWorldFailAckWire = 0x0C13;

inline constexpr std::size_t kLoginFieldWidth = 16;
inline constexpr std::size_t kLoginPayloadSize = kLoginFieldWidth * 2;
inline constexpr std::size_t kWorldHostWidth = 16;
inline constexpr std::size_t kWorldSelectAckPayloadSize = 21;
inline constexpr std::size_t kLoginWorldUserIdWidth = 16;
inline constexpr std::size_t kLoginWorldPayloadSize = 18;

struct LoginRequest {
    std::string username;
    std::string password;
};

struct LoginWorldRequest {
    std::array<Byte, kLoginWorldUserIdWidth> userId{};
    std::uint16_t clientHandle{};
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
            "Shine2005 LOGIN payload must be exactly 32 bytes");
    }

    return Result<LoginRequest>::Success(LoginRequest{
        .username = ReadFixedAscii(payload, 0, kLoginFieldWidth),
        .password = ReadFixedAscii(payload, kLoginFieldWidth, kLoginFieldWidth),
    });
}

[[nodiscard]] inline Result<LoginWorldRequest> ParseLoginWorldRequest(ByteView payload) {
    if (payload.size() != kLoginWorldPayloadSize) {
        return Result<LoginWorldRequest>::Failure(
            "Shine2005 LOGINWORLD payload must be exactly 18 bytes");
    }

    LoginWorldRequest request;
    std::copy_n(payload.begin(), request.userId.size(), request.userId.begin());
    request.clientHandle = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(payload[16]) |
        (static_cast<std::uint16_t>(payload[17]) << 8U));
    return Result<LoginWorldRequest>::Success(request);
}

[[nodiscard]] inline Result<ByteVector> EncodeWorldSelectAck(
    Byte status,
    const std::string& host,
    std::uint16_t port,
    std::uint16_t clientHandle) {
    if (host.size() > kWorldHostWidth) {
        return Result<ByteVector>::Failure(
            "Shine2005 world host exceeds 16 bytes");
    }

    ByteVector payload(kWorldSelectAckPayloadSize, 0);
    payload[0] = status;
    std::copy(host.begin(), host.end(), payload.begin() + 1);
    payload[17] = static_cast<Byte>(port & 0xFFU);
    payload[18] = static_cast<Byte>((port >> 8U) & 0xFFU);
    payload[19] = static_cast<Byte>(clientHandle & 0xFFU);
    payload[20] = static_cast<Byte>((clientHandle >> 8U) & 0xFFU);
    return Result<ByteVector>::Success(std::move(payload));
}

}
