#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace Shine::Protocol::TW2012 {

struct AvatarCreateRequest {
    std::uint8_t slot{};
    std::string name;
    std::uint8_t race{};
    std::uint8_t classId{};
    std::uint8_t gender{};
    std::uint8_t hair{};
    std::uint8_t hairColor{};
    std::uint8_t face{};
};

struct AvatarInformation {
    std::int32_t charNo{};
    std::string name;
    std::uint16_t level{1};
    std::uint8_t slot{};
    std::string map{"Rou"};
    std::uint8_t race{1};
    std::uint8_t classId{};
    std::uint8_t gender{};
    std::uint8_t hair{};
    std::uint8_t hairColor{};
    std::uint8_t face{};
    std::string loginZone{"Rou"};
    std::int32_t x{};
    std::int32_t y{};
};

[[nodiscard]] bool IsCreateClass(std::uint8_t classId) noexcept;
[[nodiscard]] bool IsKnownRace(std::uint8_t race) noexcept;
[[nodiscard]] bool IsKnownHair(std::uint8_t hair) noexcept;
[[nodiscard]] bool IsKnownHairColor(std::uint8_t hairColor) noexcept;
[[nodiscard]] bool IsKnownFace(std::uint8_t face) noexcept;

[[nodiscard]] Result<AvatarCreateRequest> ParseAvatarCreateRequest(ByteView payload);
[[nodiscard]] Result<ByteVector> EncodeAvatarCreateSuccess(const AvatarInformation& avatar);
[[nodiscard]] Result<ByteVector> EncodeAvatarCreateFailure(std::uint16_t error);
[[nodiscard]] Result<ByteVector> EncodeAvatarList(
    std::uint16_t randomId,
    std::span<const AvatarInformation> avatars);

}
