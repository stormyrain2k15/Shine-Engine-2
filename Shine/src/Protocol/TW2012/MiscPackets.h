#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <cstdint>
#include <ctime>

namespace Shine::Protocol::TW2012 {

struct ServerTimeFields {
    std::int32_t second{};
    std::int32_t minute{};
    std::int32_t hour{};
    std::int32_t monthDay{};
    std::int32_t month{};
    std::int32_t year{};
    std::int32_t weekDay{};
    std::int32_t yearDay{};
    std::int32_t isDst{};
};

inline constexpr std::size_t kTimeFromWorldPayloadSize = 36;
inline constexpr std::size_t kServerTimeNotifyPayloadSize = 37;

inline ServerTimeFields ToServerTimeFields(const std::tm& value) noexcept {
    return ServerTimeFields{
        .second = value.tm_sec,
        .minute = value.tm_min,
        .hour = value.tm_hour,
        .monthDay = value.tm_mday,
        .month = value.tm_mon,
        .year = value.tm_year,
        .weekDay = value.tm_wday,
        .yearDay = value.tm_yday,
        .isDst = value.tm_isdst,
    };
}

namespace Detail {

inline void AppendI32LE(ByteVector& out, std::int32_t value) {
    const auto raw = static_cast<std::uint32_t>(value);
    out.push_back(static_cast<Byte>(raw & 0xFFU));
    out.push_back(static_cast<Byte>((raw >> 8U) & 0xFFU));
    out.push_back(static_cast<Byte>((raw >> 16U) & 0xFFU));
    out.push_back(static_cast<Byte>((raw >> 24U) & 0xFFU));
}

inline std::int32_t ReadI32LE(ByteView payload, std::size_t offset) {
    const auto raw =
        static_cast<std::uint32_t>(payload[offset]) |
        (static_cast<std::uint32_t>(payload[offset + 1]) << 8U) |
        (static_cast<std::uint32_t>(payload[offset + 2]) << 16U) |
        (static_cast<std::uint32_t>(payload[offset + 3]) << 24U);
    return static_cast<std::int32_t>(raw);
}

inline void AppendServerTime(ByteVector& out, const ServerTimeFields& value) {
    AppendI32LE(out, value.second);
    AppendI32LE(out, value.minute);
    AppendI32LE(out, value.hour);
    AppendI32LE(out, value.monthDay);
    AppendI32LE(out, value.month);
    AppendI32LE(out, value.year);
    AppendI32LE(out, value.weekDay);
    AppendI32LE(out, value.yearDay);
    AppendI32LE(out, value.isDst);
}

}

inline ByteVector EncodeGameTimeAck(
    std::uint8_t hour,
    std::uint8_t minute,
    std::uint8_t second) {
    return ByteVector{hour, minute, second};
}

inline ByteVector EncodeTimeFromWorld(const ServerTimeFields& value) {
    ByteVector payload;
    payload.reserve(kTimeFromWorldPayloadSize);
    Detail::AppendServerTime(payload, value);
    return payload;
}

inline Result<ServerTimeFields> DecodeTimeFromWorld(ByteView payload) {
    if (payload.size() != kTimeFromWorldPayloadSize) {
        return Result<ServerTimeFields>::Failure(
            "NC_MISC_TIMEFROMWORLD_CMD payload must be 36 bytes");
    }

    return Result<ServerTimeFields>::Success(ServerTimeFields{
        .second = Detail::ReadI32LE(payload, 0),
        .minute = Detail::ReadI32LE(payload, 4),
        .hour = Detail::ReadI32LE(payload, 8),
        .monthDay = Detail::ReadI32LE(payload, 12),
        .month = Detail::ReadI32LE(payload, 16),
        .year = Detail::ReadI32LE(payload, 20),
        .weekDay = Detail::ReadI32LE(payload, 24),
        .yearDay = Detail::ReadI32LE(payload, 28),
        .isDst = Detail::ReadI32LE(payload, 32),
    });
}

inline ByteVector EncodeServerTimeNotify(
    const ServerTimeFields& value,
    std::int8_t timeZoneHoursWest) {
    auto payload = EncodeTimeFromWorld(value);
    payload.reserve(kServerTimeNotifyPayloadSize);
    payload.push_back(static_cast<Byte>(static_cast<std::uint8_t>(timeZoneHoursWest)));
    return payload;
}

}
