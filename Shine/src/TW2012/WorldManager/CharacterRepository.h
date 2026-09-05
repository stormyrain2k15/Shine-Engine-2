#pragma once

#include "Protocol/TW2012/AvatarPackets.h"

#include <cstdint>
#include <vector>

namespace Shine::TW2012::WorldManager {

enum class CharacterCreateStatus : std::uint8_t {
    Success,
    NameTaken,
    SlotOccupied,
    InvalidClass,
    BackendUnavailable,
    Failed
};

struct CharacterCreateResult {
    CharacterCreateStatus status{CharacterCreateStatus::Failed};
    std::int32_t charNo{};
};

[[nodiscard]] CharacterCreateResult ClassifyCharacterCreateOutput(std::int32_t charNo) noexcept;
[[nodiscard]] std::uint16_t ClientCreateError(CharacterCreateStatus status) noexcept;

class ICharacterRepository {
public:
    virtual ~ICharacterRepository() = default;

    virtual Result<std::vector<Protocol::TW2012::AvatarInformation>> List(
        std::uint32_t accountId) = 0;

    virtual CharacterCreateResult Create(
        std::uint32_t accountId,
        std::uint8_t worldId,
        const Protocol::TW2012::AvatarCreateRequest& request) = 0;
};

}
