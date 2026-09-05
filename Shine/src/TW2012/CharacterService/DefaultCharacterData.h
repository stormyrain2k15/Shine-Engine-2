#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace Shine::TW2012::CharacterService {

struct DefaultCharacterData {
    std::string loginZone;
    std::int32_t x{};
    std::int32_t y{};
    std::int16_t hp{};
    std::int16_t sp{};
    std::int16_t hpStones{};
    std::int16_t spStones{};
    std::int64_t money{};
};

[[nodiscard]] std::optional<DefaultCharacterData> DefaultCharacterDataForClass(
    std::uint8_t classId);

}
