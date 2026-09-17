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

namespace Shine::Protocol::Ara2016 {

inline constexpr std::uint16_t kWillLoginRequestWire = 0x0C0D;
inline constexpr std::uint16_t kWillLoginAckWire = 0x0C0E;
inline constexpr std::uint16_t kLoginWorldRequestWire = 0x0C0F;

inline constexpr std::size_t kWillLoginClientHandleOffset = 0;
inline constexpr std::size_t kWillLoginWorldIdOffset = 2;
inline constexpr std::size_t kWillLoginUserNoOffset = 3;
inline constexpr std::size_t kWillLoginUserIdOffset = 7;
inline constexpr std::size_t kWillLoginUserIdWidth = 256;
inline constexpr std::size_t kWillLoginValidationOffset = 263;
inline constexpr std::size_t kWorldValidationWidth = 64;
inline constexpr std::size_t kWillLoginSpawnAppsOffset = 327;
inline constexpr std::size_t kSpawnAppsWidth = 20;
inline constexpr std::size_t kWillLoginRequestPayloadSize = 347;
inline constexpr std::size_t kWillLoginAckOkOffset = 347;
inline constexpr std::size_t kWillLoginAckPayloadSize = 348;

inline constexpr std::size_t kLoginWorldUserIdOffset = 0;
inline constexpr std::size_t kLoginWorldValidationOffset = 256;
inline constexpr std::size_t kLoginWorldRequestPayloadSize = 320;

static_assert(kWillLoginUserIdOffset + kWillLoginUserIdWidth ==
              kWillLoginValidationOffset);
static_assert(kWillLoginValidationOffset + kWorldValidationWidth ==
              kWillLoginSpawnAppsOffset);
static_assert(kWillLoginSpawnAppsOffset + kSpawnAppsWidth ==
              kWillLoginRequestPayloadSize);
static_assert(kWillLoginAckOkOffset == kWillLoginRequestPayloadSize);
static_assert(kWillLoginAckOkOffset + 1 == kWillLoginAckPayloadSize);
static_assert(kLoginWorldValidationOffset + kWorldValidationWidth ==
              kLoginWorldRequestPayloadSize);

struct WillLoginRequest {
    std::uint16_t clientHandle{};
    std::uint8_t worldId{};
    std::uint32_t userNo{};
    std::string userId;
    std::array<Byte, kWorldValidationWidth> validation{};
    std::string spawnApps;
};

struct WillLoginAck {
    WillLoginRequest request;
    bool ok{};
};

struct LoginWorldRequest {
    std::string userId;
    std::array<Byte, kWorldValidationWidth> validation{};
};

namespace detail {

inline void WriteU16(ByteVector& payload, std::size_t offset, std::uint16_t value) {
    payload[offset] = static_cast<Byte>(value & 0xFFU);
    payload[offset + 1] = static_cast<Byte>((value >> 8U) & 0xFFU);
}

inline void WriteU32(ByteVector& payload, std::size_t offset, std::uint32_t value) {
    payload[offset] = static_cast<Byte>(value & 0xFFU);
    payload[offset + 1] = static_cast<Byte>((value >> 8U) & 0xFFU);
    payload[offset + 2] = static_cast<Byte>((value >> 16U) & 0xFFU);
    payload[offset + 3] = static_cast<Byte>((value >> 24U) & 0xFFU);
}

[[nodiscard]] inline std::uint16_t ReadU16(ByteView payload, std::size_t offset) {
    return static_cast<std::uint16_t>(payload[offset]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(payload[offset + 1]) << 8U);
}

[[nodiscard]] inline std::uint32_t ReadU32(ByteView payload, std::size_t offset) {
    return static_cast<std::uint32_t>(payload[offset]) |
        (static_cast<std::uint32_t>(payload[offset + 1]) << 8U) |
        (static_cast<std::uint32_t>(payload[offset + 2]) << 16U) |
        (static_cast<std::uint32_t>(payload[offset + 3]) << 24U);
}

[[nodiscard]] inline std::string ReadFixedString(
    ByteView payload,
    std::size_t offset,
    std::size_t width) {
    const auto first = payload.begin() + static_cast<std::ptrdiff_t>(offset);
    const auto last = first + static_cast<std::ptrdiff_t>(width);
    const auto nul = std::find(first, last, static_cast<Byte>(0));

    std::string value;
    value.reserve(static_cast<std::size_t>(nul - first));
    for (auto it = first; it != nul; ++it) {
        value.push_back(static_cast<char>(*it));
    }
    return value;
}

inline void WriteFixedString(
    ByteVector& payload,
    std::size_t offset,
    std::string_view value) {
    std::copy(value.begin(), value.end(),
              payload.begin() + static_cast<std::ptrdiff_t>(offset));
}

}

[[nodiscard]] inline Result<ByteVector> EncodeWillLoginRequest(
    const WillLoginRequest& request) {
    if (request.userId.size() > kWillLoginUserIdWidth) {
        return Result<ByteVector>::Failure(
            "Ara 2016 WILLLOGIN user id exceeds 256 bytes");
    }
    if (request.spawnApps.size() > kSpawnAppsWidth) {
        return Result<ByteVector>::Failure(
            "Ara 2016 WILLLOGIN spawnapps exceeds 20 bytes");
    }

    ByteVector payload(kWillLoginRequestPayloadSize, 0);
    detail::WriteU16(payload, kWillLoginClientHandleOffset, request.clientHandle);
    payload[kWillLoginWorldIdOffset] = request.worldId;
    detail::WriteU32(payload, kWillLoginUserNoOffset, request.userNo);
    detail::WriteFixedString(payload, kWillLoginUserIdOffset, request.userId);
    std::copy(request.validation.begin(), request.validation.end(),
              payload.begin() + static_cast<std::ptrdiff_t>(kWillLoginValidationOffset));
    detail::WriteFixedString(payload, kWillLoginSpawnAppsOffset, request.spawnApps);
    return Result<ByteVector>::Success(std::move(payload));
}

[[nodiscard]] inline Result<WillLoginRequest> DecodeWillLoginRequest(ByteView payload) {
    if (payload.size() != kWillLoginRequestPayloadSize) {
        return Result<WillLoginRequest>::Failure(
            "Ara 2016 WILLLOGIN payload must be exactly 347 bytes");
    }

    WillLoginRequest request;
    request.clientHandle = detail::ReadU16(payload, kWillLoginClientHandleOffset);
    request.worldId = payload[kWillLoginWorldIdOffset];
    request.userNo = detail::ReadU32(payload, kWillLoginUserNoOffset);
    request.userId = detail::ReadFixedString(
        payload, kWillLoginUserIdOffset, kWillLoginUserIdWidth);
    std::copy_n(
        payload.begin() + static_cast<std::ptrdiff_t>(kWillLoginValidationOffset),
        request.validation.size(),
        request.validation.begin());
    request.spawnApps = detail::ReadFixedString(
        payload, kWillLoginSpawnAppsOffset, kSpawnAppsWidth);
    return Result<WillLoginRequest>::Success(std::move(request));
}

[[nodiscard]] inline Result<ByteVector> EncodeWillLoginAck(
    const WillLoginRequest& request,
    bool ok) {
    auto encoded = EncodeWillLoginRequest(request);
    if (!encoded.ok()) return encoded;
    auto payload = std::move(encoded).value();
    payload.push_back(ok ? static_cast<Byte>(1) : static_cast<Byte>(0));
    return Result<ByteVector>::Success(std::move(payload));
}

[[nodiscard]] inline Result<WillLoginAck> DecodeWillLoginAck(ByteView payload) {
    if (payload.size() != kWillLoginAckPayloadSize) {
        return Result<WillLoginAck>::Failure(
            "Ara 2016 WILLLOGIN_ACK payload must be exactly 348 bytes");
    }
    auto request = DecodeWillLoginRequest(payload.first(kWillLoginRequestPayloadSize));
    if (!request.ok()) return Result<WillLoginAck>::Failure(request.error());
    return Result<WillLoginAck>::Success(WillLoginAck{
        .request = std::move(request).value(),
        .ok = payload[kWillLoginAckOkOffset] != 0,
    });
}

[[nodiscard]] inline Result<ByteVector> EncodeLoginWorldRequest(
    const LoginWorldRequest& request) {
    if (request.userId.size() > kWillLoginUserIdWidth) {
        return Result<ByteVector>::Failure(
            "Ara 2016 LOGINWORLD user id exceeds 256 bytes");
    }

    ByteVector payload(kLoginWorldRequestPayloadSize, 0);
    detail::WriteFixedString(payload, kLoginWorldUserIdOffset, request.userId);
    std::copy(request.validation.begin(), request.validation.end(),
              payload.begin() + static_cast<std::ptrdiff_t>(kLoginWorldValidationOffset));
    return Result<ByteVector>::Success(std::move(payload));
}

[[nodiscard]] inline Result<LoginWorldRequest> ParseLoginWorldRequest(ByteView payload) {
    if (payload.size() != kLoginWorldRequestPayloadSize) {
        return Result<LoginWorldRequest>::Failure(
            "Ara 2016 LOGINWORLD payload must be exactly 320 bytes");
    }

    LoginWorldRequest request;
    request.userId = detail::ReadFixedString(
        payload, kLoginWorldUserIdOffset, kWillLoginUserIdWidth);
    std::copy_n(
        payload.begin() + static_cast<std::ptrdiff_t>(kLoginWorldValidationOffset),
        request.validation.size(),
        request.validation.begin());
    return Result<LoginWorldRequest>::Success(std::move(request));
}

}
