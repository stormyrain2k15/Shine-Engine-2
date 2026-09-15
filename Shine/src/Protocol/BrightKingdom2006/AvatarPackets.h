#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace Shine::Protocol::BrightKingdom2006 {
namespace Detail {

inline constexpr std::size_t kRosterHeaderSize = 3;
inline constexpr std::size_t kTW2012AvatarRecordSize = 125;
inline constexpr std::size_t kAvatarRecordSize = 119;
inline constexpr std::size_t kMaxAvatars = 4;

inline constexpr std::array<Byte, 47> MakeEmptyEquipment() {
    std::array<Byte, 47> out{};
    constexpr std::array<std::size_t, 18> emptyWordOffsets{
        2, 4, 6, 8, 12, 14, 16, 18, 20, 22, 24, 26, 32, 34, 36, 38, 40, 42};
    for (const auto offset : emptyWordOffsets) {
        out[offset] = 0xFF;
        out[offset + 1] = 0xFF;
    }
    return out;
}

inline constexpr auto kEmptyEquipment = MakeEmptyEquipment();

inline void AppendRange(
    ByteVector& out,
    ByteView record,
    std::size_t begin,
    std::size_t end) {
    out.insert(
        out.end(),
        record.begin() + static_cast<std::ptrdiff_t>(begin),
        record.begin() + static_cast<std::ptrdiff_t>(end));
}

}

[[nodiscard]] inline Result<ByteVector> TranslateAvatarListFromTW2012(ByteView payload) {
    using namespace Detail;

    if (payload.size() < kRosterHeaderSize) {
        return Result<ByteVector>::Failure(
            "BK2006 avatar roster is shorter than its three-byte header");
    }

    const auto sourceCount = static_cast<std::size_t>(payload[2]);
    const auto expectedSize = kRosterHeaderSize + sourceCount * kTW2012AvatarRecordSize;
    if (payload.size() != expectedSize) {
        return Result<ByteVector>::Failure(
            "BK2006 roster source is not a valid TW2012 avatar-list payload");
    }

    const auto emitCount = std::min(sourceCount, kMaxAvatars);
    ByteVector out;
    out.reserve(kRosterHeaderSize + emitCount * kAvatarRecordSize);
    out.push_back(payload[0]);
    out.push_back(payload[1]);
    out.push_back(static_cast<Byte>(emitCount));

    for (std::size_t index = 0; index < emitCount; ++index) {
        const auto record = payload.subspan(
            kRosterHeaderSize + index * kTW2012AvatarRecordSize,
            kTW2012AvatarRecordSize);
        const auto recordStart = out.size();

        AppendRange(out, record, 0x00, 0x04); // charNo
        AppendRange(out, record, 0x04, 0x14); // name[16]
        AppendRange(out, record, 0x18, 0x1A); // level
        AppendRange(out, record, 0x1A, 0x1B); // slot
        AppendRange(out, record, 0x1B, 0x27); // loginMap[12]
        AppendRange(out, record, 0x27, 0x2C); // deleteInfo[5]
        AppendRange(out, record, 0x2C, 0x30); // packed shape[4]
        out.insert(out.end(), kEmptyEquipment.begin(), kEmptyEquipment.end());
        AppendRange(out, record, 0x5B, 0x77); // KQ tail through date

        if (out.size() - recordStart != kAvatarRecordSize) {
            return Result<ByteVector>::Failure(
                "internal BK2006 avatar record size mismatch");
        }
    }

    return Result<ByteVector>::Success(std::move(out));
}

}
