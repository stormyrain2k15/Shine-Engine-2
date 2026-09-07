#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Shine::TW2012::WorldManager {

struct CharacterLoginBridgeResult {
    Protocol::Frame response;
    std::uint8_t slot{};
    std::optional<std::int32_t> charNo;
    std::optional<std::array<Byte, 16>> characterId;
    std::vector<Protocol::Frame> postAckFrames;
};

[[nodiscard]] Result<CharacterLoginBridgeResult> BuildCharacterLoginResponse(
    ByteView rosterPayload,
    ByteView requestPayload,
    const std::string& zoneIp,
    std::uint16_t zonePort);

[[nodiscard]] Result<std::optional<Protocol::Frame>> BuildRetailPostHandoffResponse(
    std::uint16_t requestOpcode,
    ByteView requestPayload);

}
