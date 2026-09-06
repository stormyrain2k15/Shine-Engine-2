#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/CharacterDataPackets.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Shine::Protocol::TW2012 {

inline constexpr std::size_t kMapLoginWorldManagerHandleOffset = 0;
inline constexpr std::size_t kMapLoginCharacterIdOffset = 2;
inline constexpr std::size_t kMapLoginCharacterIdSize = 16;
inline constexpr std::size_t kMapLoginChecksumOffset = 18;
inline constexpr std::size_t kMapLoginChecksumSize = 960;
inline constexpr std::size_t kMapLoginRequestPayloadSize = 978;

inline constexpr std::size_t kMapLoginAckCharacterHandleOffset = 0;
inline constexpr std::size_t kMapLoginAckParameterOffset = 2;
inline constexpr std::size_t kMapLoginAckParameterSize = 228;
inline constexpr std::size_t kMapLoginAckCoordinateOffset = 230;
inline constexpr std::size_t kMapLoginAckPayloadSize = 238;

struct MapLoginRequest {
    std::uint16_t worldManagerHandle{};
    std::array<Byte, kMapLoginCharacterIdSize> characterId{};
    std::string characterIdText;
    ByteVector checksum;
};

struct MapLoginAck {
    std::uint16_t characterHandle{};
    std::array<Byte, kMapLoginAckParameterSize> parameterData{};
    std::uint32_t x{};
    std::uint32_t y{};
};

[[nodiscard]] Result<bool> ValidateZoneSeedRequest(ByteView payload);
[[nodiscard]] Result<ByteVector> EncodeZoneSeedAck(std::uint16_t xorPosition);
[[nodiscard]] Result<MapLoginRequest> ParseMapLoginRequest(ByteView payload);
[[nodiscard]] ByteVector EncodeMapLoginAck(const MapLoginAck& ack);

// Diagnostic TW2012 retail-oracle fanout observed immediately before 0x1802.
// BASE/SHAPE and registration-number fields are dynamic. The remaining starter
// state is the captured Aqua level-1 baseline until the full Character->WM->Zone
// state stream is reconstructed.
[[nodiscard]] std::vector<Frame> BuildRetailMapLoginBootstrapFrames(
    const CharacterBaseData& base,
    const CharacterShapeData& shape);

}
