#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <algorithm>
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

struct LegacyLoginIdentity {
    std::string accountId;
    std::string password;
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

}
