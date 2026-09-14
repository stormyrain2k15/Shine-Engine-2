#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Shine::Protocol::V2_2006 {

inline constexpr std::size_t kMapLoginRequestPayloadSize = 18;
inline constexpr std::size_t kMapLoginCharacterIdSize = 16;

struct MapLoginRequest {
    std::uint16_t worldManagerHandle{};
    std::array<Byte, kMapLoginCharacterIdSize> characterId{};
    std::string characterIdText;
};

[[nodiscard]] inline std::optional<std::uint8_t> TranslateClassIdToLegacy(
    std::uint8_t laterClassId) {
    if (laterClassId >= 1 && laterClassId <= 5) return laterClassId;
    if (laterClassId >= 6 && laterClassId <= 10) {
        return static_cast<std::uint8_t>(laterClassId + 2);
    }
    if (laterClassId >= 11 && laterClassId <= 15) {
        return static_cast<std::uint8_t>(laterClassId + 4);
    }
    if (laterClassId >= 16 && laterClassId <= 20) {
        return static_cast<std::uint8_t>(laterClassId + 6);
    }
    return std::nullopt;
}

[[nodiscard]] inline Result<MapLoginRequest> ParseMapLoginRequest(ByteView payload) {
    if (payload.size() != kMapLoginRequestPayloadSize) {
        return Result<MapLoginRequest>::Failure(
            "Shine V2 2006 MAP_LOGIN_REQ payload must be exactly 18 bytes");
    }

    MapLoginRequest request;
    request.worldManagerHandle = static_cast<std::uint16_t>(payload[0]) |
        (static_cast<std::uint16_t>(payload[1]) << 8U);

    for (std::size_t index = 0; index < request.characterId.size(); ++index) {
        request.characterId[index] = payload[2 + index];
    }

    std::size_t length = 0;
    while (length < request.characterId.size() && request.characterId[length] != 0) {
        ++length;
    }
    request.characterIdText.assign(
        reinterpret_cast<const char*>(request.characterId.data()), length);

    return Result<MapLoginRequest>::Success(std::move(request));
}

// September 2006 does not use the TW2012 character-state fanout immediately
// before NC_MAP_LOGIN_ACK. Static analysis of the 2006 client shows its
// 0x1038..0x103E handlers consume older character-keyed layouts, and the later
// TW2012 0x1047+ bootstrap commands are outside that dispatcher. Keep this
// generation boundary clean until native 2006 bootstrap packets are proven.
[[nodiscard]] inline std::vector<Frame> BuildPreMapLoginBootstrapFrames() {
    return {};
}

}
