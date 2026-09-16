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
inline constexpr std::string_view kExpectedBuildStamp = "20160118121313";
inline constexpr std::string_view kClientExecutableSha256 =
    "397b04842349577b5bad3513a819856a7f08a923494f7249bf3d11ca25cd8bc3";
inline constexpr std::string_view kClientPeTimestampUtc = "2016-01-18T03:16:33Z";

static_assert(kUsUserNameOffset + kUsUserNameWidth == kUsPasswordFieldOffset);
static_assert(kUsPasswordFieldOffset + kUsPasswordFieldWidth == kUsSpawnAppsOffset);
static_assert(kUsSpawnAppsOffset + kUsSpawnAppsWidth == kUsLoginPayloadSize);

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

[[nodiscard]] inline ByteVector EncodeXTrapAck() {
    return ByteVector{0x01};
}

[[nodiscard]] inline ByteVector EncodeRightVersionAck() {
    return ByteVector{0};
}

}
