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

namespace Shine::Protocol::V2_2006 {

inline constexpr std::uint16_t kLoginRequestWire = 0x0C06;
inline constexpr std::size_t kAccountIdWidth = 16;
inline constexpr std::size_t kPasswordWidth = 16;
inline constexpr std::size_t kLoginPayloadSize = kAccountIdWidth + kPasswordWidth;
inline constexpr std::size_t kWorldHostWidth = 16;
inline constexpr std::size_t kWorldTransferTokenWidth = 2;
inline constexpr std::size_t kLoginWorldPayloadSize = kAccountIdWidth + kWorldTransferTokenWidth;
inline constexpr std::size_t kWorldSelectAckPayloadSize =
    1 + kWorldHostWidth + 2 + kWorldTransferTokenWidth;

struct LegacyLoginIdentity {
    std::string accountId;
    std::string password;
};

struct LegacyLoginWorldRequest {
    std::array<Byte, kAccountIdWidth> accountId{};
    std::uint16_t token{};
};

namespace Detail {
inline std::string ReadFixedField(ByteView payload, std::size_t offset, std::size_t width) {
    std::string value;
    value.reserve(width);
    for (std::size_t index = 0; index < width; ++index) {
        value.push_back(static_cast<char>(payload[offset + index]));
    }
    while (!value.empty() && value.back() == '\0') value.pop_back();
    return value;
}

inline bool IsAscii(std::string_view value) noexcept {
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return ch <= 0x7FU;
    });
}

inline void AppendU16LE(ByteVector& out, std::uint16_t value) {
    out.push_back(static_cast<Byte>(value & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
}
}

[[nodiscard]] inline Result<LegacyLoginIdentity> ParseLoginRequest(ByteView payload) {
    if (payload.size() != kLoginPayloadSize) {
        return Result<LegacyLoginIdentity>::Failure(
            "Shine V2 2006 login payload must be exactly 32 bytes");
    }

    LegacyLoginIdentity identity;
    identity.accountId = Detail::ReadFixedField(payload, 0, kAccountIdWidth);
    identity.password = Detail::ReadFixedField(payload, kAccountIdWidth, kPasswordWidth);
    return Result<LegacyLoginIdentity>::Success(std::move(identity));
}

[[nodiscard]] inline Result<ByteVector> EncodeLoginAckPayload(
    std::string_view accountId,
    ByteView worldListPayload) {
    if (accountId.size() > kAccountIdWidth) {
        return Result<ByteVector>::Failure(
            "Shine V2 2006 login ACK account ID must fit in 16 bytes");
    }

    ByteVector payload(kAccountIdWidth, 0);
    std::copy(accountId.begin(), accountId.end(), payload.begin());
    payload.insert(payload.end(), worldListPayload.begin(), worldListPayload.end());
    return Result<ByteVector>::Success(std::move(payload));
}

[[nodiscard]] inline Result<ByteVector> EncodeWorldSelectAckPayload(
    std::uint8_t status,
    std::string_view host,
    std::uint16_t port,
    std::uint16_t token) {
    if (host.empty() || host.size() > kWorldHostWidth) {
        return Result<ByteVector>::Failure(
            "Shine V2 2006 world host must be 1..16 bytes");
    }
    if (!Detail::IsAscii(host)) {
        return Result<ByteVector>::Failure(
            "Shine V2 2006 world host must be ASCII");
    }

    ByteVector payload;
    payload.reserve(kWorldSelectAckPayloadSize);
    payload.push_back(status);
    payload.insert(payload.end(), host.begin(), host.end());
    payload.insert(payload.end(), kWorldHostWidth - host.size(), 0);
    Detail::AppendU16LE(payload, port);
    Detail::AppendU16LE(payload, token);
    return Result<ByteVector>::Success(std::move(payload));
}

[[nodiscard]] inline Result<LegacyLoginWorldRequest> ParseLoginWorldRequest(ByteView payload) {
    if (payload.size() != kLoginWorldPayloadSize) {
        return Result<LegacyLoginWorldRequest>::Failure(
            "Shine V2 2006 LOGINWORLD payload must be exactly 18 bytes");
    }

    LegacyLoginWorldRequest request;
    std::copy_n(payload.begin(), request.accountId.size(), request.accountId.begin());
    request.token = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(payload[16]) |
        (static_cast<std::uint16_t>(payload[17]) << 8U));
    return Result<LegacyLoginWorldRequest>::Success(request);
}

}
