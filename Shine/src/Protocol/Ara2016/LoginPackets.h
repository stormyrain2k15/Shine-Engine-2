#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace Shine::Protocol::Ara2016 {

inline constexpr std::uint16_t kXTrapRequestWire = 0x0C04;
inline constexpr std::uint16_t kXTrapAckWire = 0x0C05;
inline constexpr std::uint16_t kUsPasswordCheckRequestWire = 0x0C5B;
inline constexpr std::uint16_t kUsPasswordCheckAckWire = 0x0C5C;
inline constexpr std::uint16_t kUsIpBlockRequestWire = 0x0C5D;
inline constexpr std::uint16_t kUsIpBlockAckWire = 0x0C5E;
inline constexpr std::uint16_t kClientVersionCheckWire = 0x0C65;
inline constexpr std::uint16_t kClientWrongVersionAckWire = 0x0C66;
inline constexpr std::uint16_t kClientRightVersionAckWire = 0x0C67;
inline constexpr std::uint16_t kRegionalLoginRequestWire = 0x0C68;
inline constexpr std::uint16_t kUsLoginRequestWire = kRegionalLoginRequestWire;

inline constexpr std::size_t kAraXTrapClientKeySize = 29;
inline constexpr std::size_t kAraXTrapPayloadSize = 1 + kAraXTrapClientKeySize;
inline constexpr std::size_t kVersionCheckPayloadSize = 64;
inline constexpr std::size_t kRegionalLoginPayloadSize = 316;
inline constexpr std::size_t kUsLoginPayloadSize = kRegionalLoginPayloadSize;
inline constexpr std::size_t kUsUserNameOffset = 0;
inline constexpr std::size_t kUsUserNameWidth = 260;
inline constexpr std::size_t kUsPasswordFieldOffset = 260;
inline constexpr std::size_t kUsPasswordFieldWidth = 36;
inline constexpr std::size_t kUsSpawnAppsOffset = 296;
inline constexpr std::size_t kUsSpawnAppsWidth = 20;

inline constexpr std::size_t kUsPasswordCheckRequestPayloadSize = 338;
inline constexpr std::size_t kUsPasswordCheckRequestClientHandleOffset = 0;
inline constexpr std::size_t kUsPasswordCheckRequestUserNameOffset = 2;
inline constexpr std::size_t kUsPasswordCheckRequestPasswordOffset = 262;
inline constexpr std::size_t kUsPasswordCheckRequestUserIpOffset = 298;
inline constexpr std::size_t kUsPasswordCheckRequestSpawnAppsOffset = 318;

inline constexpr std::size_t kUsPasswordCheckAckPayloadSize = 353;
inline constexpr std::size_t kUsPasswordCheckAckClientHandleOffset = 0;
inline constexpr std::size_t kUsPasswordCheckAckStatusOffset = 2;
inline constexpr std::size_t kUsPasswordCheckAckUserNoOffset = 4;
inline constexpr std::size_t kUsPasswordCheckAckUserNameOffset = 8;
inline constexpr std::size_t kUsPasswordCheckAckPasswordOffset = 268;
inline constexpr std::size_t kUsPasswordCheckAckUserIpOffset = 304;
inline constexpr std::size_t kUsPasswordCheckAckAuthIdOffset = 324;
inline constexpr std::size_t kUsPasswordCheckAckBlockOffset = 325;
inline constexpr std::size_t kUsPasswordCheckAckIsLoginableOffset = 329;
inline constexpr std::size_t kUsPasswordCheckAckSpawnAppsOffset = 333;

inline constexpr std::size_t kUsIpBlockRequestPayloadSize = 379;
inline constexpr std::size_t kUsIpBlockRequestLoginDataOffset = 0;
inline constexpr std::size_t kUsIpBlockRequestUserNoOffset = 353;
inline constexpr std::size_t kUsIpBlockRequestClientLookupKeyOffset = 357;
inline constexpr std::size_t kUsIpBlockRequestUserIpOffset = 359;

inline constexpr std::size_t kUsIpBlockAckPayloadSize = 356;
inline constexpr std::size_t kUsIpBlockAckLoginDataOffset = 0;
inline constexpr std::size_t kUsIpBlockAckClientLookupKeyOffset = 353;
inline constexpr std::size_t kUsIpBlockAckBlockedOffset = 355;

inline constexpr std::string_view kExpectedBuildStamp = "20160118121313";
inline constexpr std::string_view kClientExecutableSha256 =
    "397b04842349577b5bad3513a819856a7f08a923494f7249bf3d11ca25cd8bc3";
inline constexpr std::string_view kClientPeTimestampUtc = "2016-01-18T03:16:33Z";

static_assert(kUsUserNameOffset + kUsUserNameWidth == kUsPasswordFieldOffset);
static_assert(kUsPasswordFieldOffset + kUsPasswordFieldWidth == kUsSpawnAppsOffset);
static_assert(kUsSpawnAppsOffset + kUsSpawnAppsWidth == kUsLoginPayloadSize);
static_assert(kUsPasswordCheckRequestUserNameOffset + kUsUserNameWidth ==
              kUsPasswordCheckRequestPasswordOffset);
static_assert(kUsPasswordCheckRequestPasswordOffset + kUsPasswordFieldWidth ==
              kUsPasswordCheckRequestUserIpOffset);
static_assert(kUsPasswordCheckRequestUserIpOffset + 20 ==
              kUsPasswordCheckRequestSpawnAppsOffset);
static_assert(kUsPasswordCheckRequestSpawnAppsOffset + kUsSpawnAppsWidth ==
              kUsPasswordCheckRequestPayloadSize);
static_assert(kUsPasswordCheckAckSpawnAppsOffset + kUsSpawnAppsWidth ==
              kUsPasswordCheckAckPayloadSize);
static_assert(kUsIpBlockRequestUserIpOffset + 20 == kUsIpBlockRequestPayloadSize);
static_assert(kUsIpBlockAckBlockedOffset + 1 == kUsIpBlockAckPayloadSize);

struct XTrapRequest {
    Byte clientKeyLength{};
    std::string clientKey;
};

struct VersionCheckRequest {
    std::string buildStamp;
};

struct UsLoginRequest {
    std::string userName;
    std::string passwordField;
    std::string spawnApps;
};

struct UsPasswordCheckAck {
    std::uint16_t clientHandle{};
    std::uint16_t statusCode{};
    std::int32_t userNo{};
    std::string userName;
    std::string passwordField;
    std::string userIp;
    Byte authId{};
    std::int32_t block{};
    std::int32_t isLoginable{};
    std::string spawnApps;
};

struct UsIpBlockAck {
    UsPasswordCheckAck loginData;
    std::uint16_t clientLookupKey{};
    Byte blocked{};
};

[[nodiscard]] inline std::string ReadFixedBytes(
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

[[nodiscard]] inline std::uint16_t ReadU16(ByteView payload, std::size_t offset) {
    return static_cast<std::uint16_t>(payload[offset]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(payload[offset + 1]) << 8);
}

[[nodiscard]] inline std::int32_t ReadI32(ByteView payload, std::size_t offset) {
    const auto bits = static_cast<std::uint32_t>(payload[offset]) |
        (static_cast<std::uint32_t>(payload[offset + 1]) << 8) |
        (static_cast<std::uint32_t>(payload[offset + 2]) << 16) |
        (static_cast<std::uint32_t>(payload[offset + 3]) << 24);
    return static_cast<std::int32_t>(bits);
}

inline void WriteU16(ByteVector& payload, std::size_t offset, std::uint16_t value) {
    payload[offset] = static_cast<Byte>(value & 0xFF);
    payload[offset + 1] = static_cast<Byte>((value >> 8) & 0xFF);
}

inline void WriteI32(ByteVector& payload, std::size_t offset, std::int32_t value) {
    const auto bits = static_cast<std::uint32_t>(value);
    payload[offset] = static_cast<Byte>(bits & 0xFF);
    payload[offset + 1] = static_cast<Byte>((bits >> 8) & 0xFF);
    payload[offset + 2] = static_cast<Byte>((bits >> 16) & 0xFF);
    payload[offset + 3] = static_cast<Byte>((bits >> 24) & 0xFF);
}

[[nodiscard]] inline bool WriteFixedBytes(
    ByteVector& payload,
    std::size_t offset,
    std::size_t width,
    std::string_view value) {
    if (value.size() > width) return false;
    std::copy(value.begin(), value.end(),
              payload.begin() + static_cast<std::ptrdiff_t>(offset));
    return true;
}

[[nodiscard]] inline bool IsLowerHexMd5(std::string_view value) {
    if (value.size() != 32) return false;
    return std::all_of(value.begin(), value.end(), [](char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
    });
}

[[nodiscard]] inline Result<XTrapRequest> ParseXTrapRequest(ByteView payload) {
    if (payload.size() != kAraXTrapPayloadSize) {
        return Result<XTrapRequest>::Failure(
            "Ara 2016 XTrap payload must be exactly 30 bytes");
    }
    if (payload[0] != kAraXTrapClientKeySize) {
        return Result<XTrapRequest>::Failure(
            "Ara 2016 XTrap key length must be exactly 29 bytes including NUL");
    }
    if (payload.back() != 0) {
        return Result<XTrapRequest>::Failure(
            "Ara 2016 XTrap key must be NUL terminated");
    }
    const auto keyBegin = payload.begin() + 1;
    const auto keyEnd = payload.end() - 1;
    if (std::find(keyBegin, keyEnd, static_cast<Byte>(0)) != keyEnd) {
        return Result<XTrapRequest>::Failure(
            "Ara 2016 XTrap key contains an embedded NUL");
    }

    std::string clientKey;
    clientKey.reserve(static_cast<std::size_t>(keyEnd - keyBegin));
    for (auto it = keyBegin; it != keyEnd; ++it) {
        clientKey.push_back(static_cast<char>(*it));
    }

    return Result<XTrapRequest>::Success(XTrapRequest{
        .clientKeyLength = payload[0],
        .clientKey = std::move(clientKey),
    });
}

[[nodiscard]] inline Result<VersionCheckRequest> ParseVersionCheckRequest(ByteView payload) {
    if (payload.size() != kVersionCheckPayloadSize) {
        return Result<VersionCheckRequest>::Failure(
            "Ara 2016 client version payload must be exactly 64 bytes");
    }

    std::size_t nul = 0;
    while (nul < payload.size() && payload[nul] != 0) ++nul;
    if (nul == payload.size()) {
        return Result<VersionCheckRequest>::Failure(
            "Ara 2016 client version payload is missing its NUL terminator");
    }

    std::string buildStamp;
    buildStamp.reserve(nul);
    for (std::size_t i = 0; i < nul; ++i) {
        buildStamp.push_back(static_cast<char>(payload[i]));
    }

    return Result<VersionCheckRequest>::Success(VersionCheckRequest{
        .buildStamp = std::move(buildStamp),
    });
}

[[nodiscard]] inline Result<UsLoginRequest> ParseUsLoginRequest(ByteView payload) {
    if (payload.size() != kUsLoginPayloadSize) {
        return Result<UsLoginRequest>::Failure(
            "Ara 2016 US login payload must be exactly 316 bytes");
    }

    return Result<UsLoginRequest>::Success(UsLoginRequest{
        .userName = ReadFixedBytes(payload, kUsUserNameOffset, kUsUserNameWidth),
        .passwordField = ReadFixedBytes(
            payload,
            kUsPasswordFieldOffset,
            kUsPasswordFieldWidth),
        .spawnApps = ReadFixedBytes(payload, kUsSpawnAppsOffset, kUsSpawnAppsWidth),
    });
}

[[nodiscard]] inline Result<ByteVector> EncodeUsPasswordCheckRequest(
    ByteView usLoginPayload,
    std::uint16_t clientHandle,
    std::string_view clientIp) {
    if (usLoginPayload.size() != kUsLoginPayloadSize) {
        return Result<ByteVector>::Failure(
            "Ara 2016 US login payload must be exactly 316 bytes");
    }
    if (clientIp.size() > 20) {
        return Result<ByteVector>::Failure(
            "Ara 2016 US password-check client IP exceeds 20 bytes");
    }

    ByteVector result(kUsPasswordCheckRequestPayloadSize, 0);
    WriteU16(result, kUsPasswordCheckRequestClientHandleOffset, clientHandle);
    std::copy_n(
        usLoginPayload.begin() + static_cast<std::ptrdiff_t>(kUsUserNameOffset),
        kUsUserNameWidth,
        result.begin() + static_cast<std::ptrdiff_t>(kUsPasswordCheckRequestUserNameOffset));
    std::copy_n(
        usLoginPayload.begin() + static_cast<std::ptrdiff_t>(kUsPasswordFieldOffset),
        kUsPasswordFieldWidth,
        result.begin() + static_cast<std::ptrdiff_t>(kUsPasswordCheckRequestPasswordOffset));
    WriteFixedBytes(result, kUsPasswordCheckRequestUserIpOffset, 20, clientIp);
    std::copy_n(
        usLoginPayload.begin() + static_cast<std::ptrdiff_t>(kUsSpawnAppsOffset),
        kUsSpawnAppsWidth,
        result.begin() + static_cast<std::ptrdiff_t>(kUsPasswordCheckRequestSpawnAppsOffset));
    return Result<ByteVector>::Success(std::move(result));
}

[[nodiscard]] inline Result<ByteVector> EncodeUsPasswordCheckRequest(
    const UsLoginRequest& request,
    std::uint16_t clientHandle,
    std::string_view clientIp) {
    if (request.userName.size() > kUsUserNameWidth ||
        request.passwordField.size() > kUsPasswordFieldWidth ||
        request.spawnApps.size() > kUsSpawnAppsWidth) {
        return Result<ByteVector>::Failure(
            "Ara 2016 US login fields exceed their native widths");
    }

    ByteVector loginPayload(kUsLoginPayloadSize, 0);
    WriteFixedBytes(loginPayload, kUsUserNameOffset, kUsUserNameWidth, request.userName);
    WriteFixedBytes(
        loginPayload,
        kUsPasswordFieldOffset,
        kUsPasswordFieldWidth,
        request.passwordField);
    WriteFixedBytes(loginPayload, kUsSpawnAppsOffset, kUsSpawnAppsWidth, request.spawnApps);
    return EncodeUsPasswordCheckRequest(loginPayload, clientHandle, clientIp);
}

[[nodiscard]] inline Result<UsPasswordCheckAck> ParseUsPasswordCheckAck(ByteView payload) {
    if (payload.size() != kUsPasswordCheckAckPayloadSize) {
        return Result<UsPasswordCheckAck>::Failure(
            "Ara 2016 US password-check ACK must be exactly 353 bytes");
    }

    return Result<UsPasswordCheckAck>::Success(UsPasswordCheckAck{
        .clientHandle = ReadU16(payload, kUsPasswordCheckAckClientHandleOffset),
        .statusCode = ReadU16(payload, kUsPasswordCheckAckStatusOffset),
        .userNo = ReadI32(payload, kUsPasswordCheckAckUserNoOffset),
        .userName = ReadFixedBytes(payload, kUsPasswordCheckAckUserNameOffset, 260),
        .passwordField = ReadFixedBytes(payload, kUsPasswordCheckAckPasswordOffset, 36),
        .userIp = ReadFixedBytes(payload, kUsPasswordCheckAckUserIpOffset, 20),
        .authId = payload[kUsPasswordCheckAckAuthIdOffset],
        .block = ReadI32(payload, kUsPasswordCheckAckBlockOffset),
        .isLoginable = ReadI32(payload, kUsPasswordCheckAckIsLoginableOffset),
        .spawnApps = ReadFixedBytes(payload, kUsPasswordCheckAckSpawnAppsOffset, 20),
    });
}

[[nodiscard]] inline Result<ByteVector> EncodeUsIpBlockRequest(
    ByteView passwordCheckAck,
    std::uint16_t clientLookupKey,
    std::string_view clientIp) {
    const auto parsed = ParseUsPasswordCheckAck(passwordCheckAck);
    if (!parsed.ok()) {
        return Result<ByteVector>::Failure(
            "Ara 2016 US IP-block request requires a 353-byte password-check ACK");
    }
    if (clientIp.size() > 20) {
        return Result<ByteVector>::Failure(
            "Ara 2016 US IP-block client IP exceeds 20 bytes");
    }

    ByteVector result(kUsIpBlockRequestPayloadSize, 0);
    std::copy(passwordCheckAck.begin(), passwordCheckAck.end(), result.begin());
    WriteI32(result, kUsIpBlockRequestUserNoOffset, parsed.value().userNo);
    WriteU16(result, kUsIpBlockRequestClientLookupKeyOffset, clientLookupKey);
    WriteFixedBytes(result, kUsIpBlockRequestUserIpOffset, 20, clientIp);
    return Result<ByteVector>::Success(std::move(result));
}

[[nodiscard]] inline Result<UsIpBlockAck> ParseUsIpBlockAck(ByteView payload) {
    if (payload.size() != kUsIpBlockAckPayloadSize) {
        return Result<UsIpBlockAck>::Failure(
            "Ara 2016 US IP-block ACK must be exactly 356 bytes");
    }

    const ByteView loginData(payload.data(), kUsPasswordCheckAckPayloadSize);
    auto parsed = ParseUsPasswordCheckAck(loginData);
    if (!parsed.ok()) {
        return Result<UsIpBlockAck>::Failure(
            "Ara 2016 US IP-block ACK contains malformed login data");
    }

    return Result<UsIpBlockAck>::Success(UsIpBlockAck{
        .loginData = std::move(parsed).value(),
        .clientLookupKey = ReadU16(payload, kUsIpBlockAckClientLookupKeyOffset),
        .blocked = payload[kUsIpBlockAckBlockedOffset],
    });
}

[[nodiscard]] inline ByteVector EncodeXTrapAck() {
    return ByteVector{0x01};
}

[[nodiscard]] inline ByteVector EncodeRightVersionAck() {
    return ByteVector{0};
}

}
