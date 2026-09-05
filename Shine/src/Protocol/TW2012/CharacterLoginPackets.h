#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <cstdint>
#include <string>

namespace Shine::Protocol::TW2012 {

struct CharacterLoginRequest {
    std::uint8_t slot{};
};

[[nodiscard]] Result<CharacterLoginRequest> ParseCharacterLoginRequest(ByteView payload);
[[nodiscard]] Result<ByteVector> EncodeCharacterLoginAck(
    const std::string& zoneIp,
    std::uint16_t zonePort);
[[nodiscard]] ByteVector EncodeCharacterLoginFailure(std::uint16_t error);

}
