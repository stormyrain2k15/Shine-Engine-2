#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/TW2012/Opcodes.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace Shine::Protocol::TW2012 {

inline constexpr OpcodeDef kMidGetMapInfoRequest = Define(0x3001);
inline constexpr OpcodeDef kMidGetMapInfoAck = Define(0x3002);
inline constexpr std::size_t kMidName3Size = 12;
inline constexpr std::size_t kMidSubRangeTextSize = 4;
inline constexpr std::size_t kMidMapInfoSize = 22;

using MidName3 = std::array<Byte, kMidName3Size>;

struct MidGetMapInfoRequest {
    std::vector<MidName3> mapNames;
};

struct MidMapInfo {
    MidName3 mapName{};
    std::array<Byte, kMidSubRangeTextSize> subFrom{};
    std::array<Byte, kMidSubRangeTextSize> subTo{};
    std::uint16_t zoneNo{};
};

[[nodiscard]] inline Result<MidName3> MakeMidName3(std::string_view text) {
    if (text.empty() || text.size() > kMidName3Size) {
        return Result<MidName3>::Failure("TW2012 MID Name3 must contain 1..12 bytes");
    }
    MidName3 out{};
    for (std::size_t i = 0; i < text.size(); ++i) {
        out[i] = static_cast<Byte>(static_cast<unsigned char>(text[i]));
    }
    return Result<MidName3>::Success(out);
}

[[nodiscard]] inline std::string MidName3Text(const MidName3& name) {
    std::string out;
    for (const auto byte : name) {
        if (byte == 0) break;
        out.push_back(static_cast<char>(byte));
    }
    return out;
}

[[nodiscard]] inline Result<MidGetMapInfoRequest> DecodeMidGetMapInfoRequest(ByteView payload) {
    if (payload.size() < 2) {
        return Result<MidGetMapInfoRequest>::Failure(
            "NC_MID_GET_MAP_INFO_REQ payload must contain a 2-byte map count");
    }

    const auto count = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(payload[0]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(payload[1]) << 8U));
    const auto expected = static_cast<std::size_t>(2) +
        (static_cast<std::size_t>(count) * kMidName3Size);
    if (payload.size() != expected) {
        return Result<MidGetMapInfoRequest>::Failure(
            "NC_MID_GET_MAP_INFO_REQ payload length does not match nMapCnt * Name3[12]");
    }

    MidGetMapInfoRequest request;
    request.mapNames.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        MidName3 name{};
        const auto offset = static_cast<std::size_t>(2) + (i * kMidName3Size);
        for (std::size_t j = 0; j < name.size(); ++j) name[j] = payload[offset + j];
        request.mapNames.push_back(name);
    }
    return Result<MidGetMapInfoRequest>::Success(std::move(request));
}

[[nodiscard]] inline Result<ByteVector> EncodeMidGetMapInfoAck(
    const std::vector<MidMapInfo>& maps) {
    if (maps.size() > 0xFFFFU) {
        return Result<ByteVector>::Failure("NC_MID_GET_MAP_INFO_ACK map count exceeds u16");
    }

    const auto count = static_cast<std::uint16_t>(maps.size());
    ByteVector payload;
    payload.reserve(2 + (maps.size() * kMidMapInfoSize));
    payload.push_back(static_cast<Byte>(count & 0x00FFU));
    payload.push_back(static_cast<Byte>((count >> 8U) & 0x00FFU));
    for (const auto& map : maps) {
        payload.insert(payload.end(), map.mapName.begin(), map.mapName.end());
        payload.insert(payload.end(), map.subFrom.begin(), map.subFrom.end());
        payload.insert(payload.end(), map.subTo.begin(), map.subTo.end());
        payload.push_back(static_cast<Byte>(map.zoneNo & 0x00FFU));
        payload.push_back(static_cast<Byte>((map.zoneNo >> 8U) & 0x00FFU));
    }
    return Result<ByteVector>::Success(std::move(payload));
}

[[nodiscard]] inline Result<std::vector<MidMapInfo>> DecodeMidGetMapInfoAck(ByteView payload) {
    if (payload.size() < 2) {
        return Result<std::vector<MidMapInfo>>::Failure(
            "NC_MID_GET_MAP_INFO_ACK payload must contain a 2-byte map count");
    }
    const auto count = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(payload[0]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(payload[1]) << 8U));
    const auto expected = static_cast<std::size_t>(2) +
        (static_cast<std::size_t>(count) * kMidMapInfoSize);
    if (payload.size() != expected) {
        return Result<std::vector<MidMapInfo>>::Failure(
            "NC_MID_GET_MAP_INFO_ACK payload length does not match nMapCnt * MID_MAP_INFO[22]");
    }

    std::vector<MidMapInfo> maps;
    maps.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto offset = static_cast<std::size_t>(2) + (i * kMidMapInfoSize);
        MidMapInfo map;
        for (std::size_t j = 0; j < map.mapName.size(); ++j) map.mapName[j] = payload[offset + j];
        for (std::size_t j = 0; j < map.subFrom.size(); ++j) map.subFrom[j] = payload[offset + 12 + j];
        for (std::size_t j = 0; j < map.subTo.size(); ++j) map.subTo[j] = payload[offset + 16 + j];
        map.zoneNo = static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(payload[offset + 20]) |
            static_cast<std::uint16_t>(static_cast<std::uint16_t>(payload[offset + 21]) << 8U));
        maps.push_back(map);
    }
    return Result<std::vector<MidMapInfo>>::Success(std::move(maps));
}

}
