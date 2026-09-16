#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace Shine::Protocol::Ara2016 {

inline constexpr std::uint16_t kClientVersionCheckWire = 0x0C65;
inline constexpr std::uint16_t kClientWrongVersionAckWire = 0x0C66;
inline constexpr std::uint16_t kClientRightVersionAckWire = 0x0C67;
inline constexpr std::uint16_t kRegionalLoginRequestWire = 0x0C68;

inline constexpr std::size_t kVersionCheckPayloadSize = 64;
inline constexpr std::size_t kRegionalLoginPayloadSize = 316;
inline constexpr std::string_view kExpectedBuildStamp = "20160118121313";
inline constexpr std::string_view kClientExecutableSha256 =
    "397b04842349577b5bad3513a819856a7f08a923494f7249bf3d11ca25cd8bc3";
inline constexpr std::string_view kClientPeTimestampUtc = "2016-01-18T03:16:33Z";

struct VersionCheckRequest {
    std::string buildStamp;
};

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

[[nodiscard]] inline ByteVector EncodeRightVersionAck() {
    return ByteVector{0};
}

}
