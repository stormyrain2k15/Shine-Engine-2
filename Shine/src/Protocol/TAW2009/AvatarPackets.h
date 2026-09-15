#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <cstddef>
#include <utility>

namespace Shine::Protocol::TAW2009 {

inline constexpr std::size_t kAvatarRecordSize = 0x75;
inline constexpr std::size_t kMaximumAvatarCount = 4;
inline constexpr std::size_t kTW2012AvatarRecordSize = 0x7D;

[[nodiscard]] inline Result<ByteVector> ConvertAvatarListFromTW2012(ByteView payload) {
    if (payload.size() < 3) {
        return Result<ByteVector>::Failure(
            "TAW2009 avatar roster is shorter than its 3-byte header");
    }

    const Byte count = payload[2];
    if (count == 0xFF) {
        if (payload.size() != 3) {
            return Result<ByteVector>::Failure(
                "TAW2009 avatar roster failure payload must be exactly 3 bytes");
        }
        return Result<ByteVector>::Success(ByteVector(payload.begin(), payload.end()));
    }

    if (count > kMaximumAvatarCount) {
        return Result<ByteVector>::Failure(
            "TAW2009 avatar roster exceeds the four-avatar limit");
    }

    const auto expectedSourceSize =
        static_cast<std::size_t>(3) +
        static_cast<std::size_t>(count) * kTW2012AvatarRecordSize;
    if (payload.size() != expectedSourceSize) {
        return Result<ByteVector>::Failure(
            "TAW2009 source roster does not match the TW2012 125-byte record layout");
    }

    ByteVector out;
    out.reserve(3 + static_cast<std::size_t>(count) * kAvatarRecordSize);
    out.insert(out.end(), payload.begin(), payload.begin() + 3);

    for (std::size_t index = 0; index < count; ++index) {
        const auto sourceOffset = 3 + index * kTW2012AvatarRecordSize;
        const ByteView record(payload.data() + sourceOffset, kTW2012AvatarRecordSize);

        out.insert(out.end(), record.begin(), record.begin() + 0x59);
        out.insert(out.end(), record.begin() + 0x5B, record.begin() + 0x77);
    }

    const auto expectedOutputSize =
        static_cast<std::size_t>(3) +
        static_cast<std::size_t>(count) * kAvatarRecordSize;
    if (out.size() != expectedOutputSize) {
        return Result<ByteVector>::Failure(
            "TAW2009 internal avatar roster size mismatch");
    }

    return Result<ByteVector>::Success(std::move(out));
}

}
