#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace Shine::Protocol::TW2012 {

inline constexpr std::size_t kMapLoginWorldManagerHandleOffset = 0;
inline constexpr std::size_t kMapLoginCharacterIdOffset = 2;
inline constexpr std::size_t kMapLoginCharacterIdSize = 16;
inline constexpr std::size_t kMapLoginChecksumOffset = 18;
inline constexpr std::size_t kMapLoginChecksumSize = 960;
inline constexpr std::size_t kMapLoginRequestPayloadSize = 978;

struct MapLoginRequest {
    std::uint16_t worldManagerHandle{};
    std::array<Byte, kMapLoginCharacterIdSize> characterId{};
    std::string characterIdText;
    ByteVector checksum;
};

[[nodiscard]] Result<bool> ValidateZoneSeedRequest(ByteView payload);
[[nodiscard]] Result<ByteVector> EncodeZoneSeedAck(std::uint16_t xorPosition);
[[nodiscard]] Result<MapLoginRequest> ParseMapLoginRequest(ByteView payload);

}
