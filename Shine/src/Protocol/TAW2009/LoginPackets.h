#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace Shine::Protocol::TAW2009 {

inline constexpr std::uint16_t kLoginRequestWire = 0x0C06;
inline constexpr std::uint16_t kLoginFailAckWire = 0x0C09;
inline constexpr std::uint16_t kLoginAckWire = 0x0C0A;
inline constexpr std::uint16_t kWorldSelectRequestWire = 0x0C0B;
inline constexpr std::uint16_t kWorldSelectAckWire = 0x0C0C;
inline constexpr std::uint16_t kLoginWorldRequestWire = 0x0C0F;
inline constexpr std::uint16_t kLoginWorldAckWire = 0x0C14;

inline constexpr std::size_t kLoginUserIdWidth = 18;
inline constexpr std::size_t kLoginPasswordWidth = 16;
inline constexpr std::size_t kLoginPayloadSize = kLoginUserIdWidth + kLoginPasswordWidth;
inline constexpr std::size_t kLoginWorldUserIdWidth = 18;
inline constexpr std::size_t kLoginWorldPayloadSize = kLoginWorldUserIdWidth + 2;
inline constexpr std::size_t kWorldHostWidth = 16;
inline constexpr std::size_t kWorldSelectAckPayloadSize = 21;

struct LoginRequest {
    std::string username;
    std::string password;
};

struct LoginWorldRequest {
    std::array<Byte, kLoginWorldUserIdWidth> userId{};
    std::uint16_t validation{};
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

[[nodiscard]] inline std::array<Byte, kLoginWorldUserIdWidth> PackLoginUserId(
    std::string_view userId) {
    std::array<Byte, kLoginWorldUserIdWidth> packed{};
    const auto count = (std::min)(userId.size(), packed.size());
    for (std::size_t i = 0; i < count; ++i) {
        packed[i] = static_cast<Byte>(static_cast<unsigned char>(userId[i]));
    }
    return packed;
}

[[nodiscard]] inline Result<LoginRequest> ParseLoginRequest(ByteView payload) {
    if (payload.size() != kLoginPayloadSize) {
        return Result<LoginRequest>::Failure(
            "TAW2009 LOGIN payload must be exactly 34 bytes");
    }

    return Result<LoginRequest>::Success(LoginRequest{
        .username = ReadFixedAscii(payload, 0, kLoginUserIdWidth),
        .password = ReadFixedAscii(payload, kLoginUserIdWidth, kLoginPasswordWidth),
    });
}

[[nodiscard]] inline Result<LoginWorldRequest> ParseLoginWorldRequest(ByteView payload) {
    if (payload.size() != kLoginWorldPayloadSize) {
        return Result<LoginWorldRequest>::Failure(
            "TAW2009 LOGINWORLD payload must be exactly 20 bytes");
    }

    LoginWorldRequest request;
    std::copy_n(payload.begin(), request.userId.size(), request.userId.begin());
    request.validation = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(payload[18]) |
        (static_cast<std::uint16_t>(payload[19]) << 8U));
    return Result<LoginWorldRequest>::Success(request);
}

[[nodiscard]] inline Result<ByteVector> EncodeLoginAck(
    std::string_view userId,
    ByteView worldListPayload) {
    if (userId.size() > kLoginWorldUserIdWidth) {
        return Result<ByteVector>::Failure(
            "TAW2009 login user id exceeds the native 18-byte field");
    }
    if (!std::all_of(userId.begin(), userId.end(), [](unsigned char ch) { return ch <= 0x7FU; })) {
        return Result<ByteVector>::Failure("TAW2009 login user id must be ASCII");
    }
    if (worldListPayload.empty()) {
        return Result<ByteVector>::Failure("TAW2009 world list payload is empty");
    }

    const auto packedUserId = PackLoginUserId(userId);
    ByteVector payload;
    payload.reserve(packedUserId.size() + worldListPayload.size());
    payload.insert(payload.end(), packedUserId.begin(), packedUserId.end());
    payload.insert(payload.end(), worldListPayload.begin(), worldListPayload.end());
    return Result<ByteVector>::Success(std::move(payload));
}

[[nodiscard]] inline Result<ByteVector> EncodeWorldSelectAck(
    Byte status,
    std::string_view host,
    std::uint16_t port,
    std::uint16_t validation) {
    if (host.empty() || host.size() > kWorldHostWidth) {
        return Result<ByteVector>::Failure(
            "TAW2009 world host must be 1..16 bytes");
    }
    if (!std::all_of(host.begin(), host.end(), [](unsigned char ch) { return ch <= 0x7FU; })) {
        return Result<ByteVector>::Failure("TAW2009 world host must be ASCII");
    }

    ByteVector payload(kWorldSelectAckPayloadSize, 0);
    payload[0] = status;
    std::copy(host.begin(), host.end(), payload.begin() + 1);
    payload[17] = static_cast<Byte>(port & 0xFFU);
    payload[18] = static_cast<Byte>((port >> 8U) & 0xFFU);
    payload[19] = static_cast<Byte>(validation & 0xFFU);
    payload[20] = static_cast<Byte>((validation >> 8U) & 0xFFU);
    return Result<ByteVector>::Success(std::move(payload));
}

}
