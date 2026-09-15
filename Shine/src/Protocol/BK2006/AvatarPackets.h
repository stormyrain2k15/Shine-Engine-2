#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <algorithm>
#include <cstddef>

namespace Shine::Protocol::BK2006 {

inline constexpr std::size_t kAvatarRecordSize = 0x77;
inline constexpr std::size_t kMaximumAvatarCount = 4;
inline constexpr std::size_t kTW2012AvatarRecordSize = 0x7D;

[[nodiscard]] inline Result<ByteVector> ConvertAvatarListFromTW2012(ByteView payload) {
    if (payload.size() < 3) {
        return Result<ByteVector>::Failure(
            "BK2006 avatar roster is shorter than its 3-byte header");
    }

    const Byte count = payload[2];
    if (count == 0xFF) {
        if (payload.size() != 3) {
            return Result<ByteVector>::Failure(
                "BK2006 avatar roster failure payload must be exactly 3 bytes");
        }
        return Result<ByteVector>::Success(ByteVector(payload.begin(), payload.end()));
    }

    if (count > kMaximumAvatarCount) {
        return Result<ByteVector>::Failure(
            "BK2006 avatar roster exceeds the four-avatar limit");
    }

    const auto expectedSize =
        static_cast<std::size_t>(3) +
        static_cast<std::size_t>(count) * kTW2012AvatarRecordSize;
    if (payload.size() != expectedSize) {
        return Result<ByteVector>::Failure(
            "BK2006 source roster does not match the TW2012 125-byte record layout");
    }

    ByteVector out;
    out.reserve(3 + static_cast<std::size_t>(count) * kAvatarRecordSize);
    out.insert(out.end(), payload.begin(), payload.begin() + 3);

    for (std::size_t index = 0; index < count; ++index) {
        const auto sourceOffset = 3 + index * kTW2012AvatarRecordSize;
        const ByteView record(payload.data() + sourceOffset, kTW2012AvatarRecordSize);

        if (std::any_of(record.begin() + 0x14, record.begin() + 0x18,
                        [](Byte byte) { return byte != 0; })) {
            return Result<ByteVector>::Failure(
                "BK2006 avatar name exceeds the native 16-byte field");
        }

        if (!std::all_of(record.begin() + 0x30, record.begin() + 0x5B,
                         [](Byte byte) { return byte == 0xFF; })) {
            return Result<ByteVector>::Failure(
                "BK2006 equipment translation is not reconstructed for non-empty equipment");
        }

        const auto append = [&](std::size_t offset, std::size_t length) {
            out.insert(
                out.end(),
                record.begin() + static_cast<std::ptrdiff_t>(offset),
                record.begin() + static_cast<std::ptrdiff_t>(offset + length));
        };

        append(0x00, 4);   // charNo
        append(0x04, 16);  // name
        append(0x18, 2);   // level
        append(0x1A, 1);   // slot
        append(0x1B, 12);  // login map
        append(0x27, 5);   // delete information
        append(0x2C, 4);   // shape
        out.insert(out.end(), 0x2F, 0xFF); // native 47-byte equipment/brief-look block
        append(0x5B, 0x1C); // KQ handle/map, coordinates, date/state
    }

    const auto expectedOutputSize =
        static_cast<std::size_t>(3) +
        static_cast<std::size_t>(count) * kAvatarRecordSize;
    if (out.size() != expectedOutputSize) {
        return Result<ByteVector>::Failure(
            "BK2006 internal avatar roster size mismatch");
    }

    return Result<ByteVector>::Success(std::move(out));
}

}
