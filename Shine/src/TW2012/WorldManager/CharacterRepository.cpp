#include "TW2012/WorldManager/CharacterRepository.h"

namespace Shine::TW2012::WorldManager {

CharacterCreateResult ClassifyCharacterCreateOutput(std::int32_t charNo) noexcept {
    if (charNo > 0) return {CharacterCreateStatus::Success, charNo};
    if (charNo == -1) return {CharacterCreateStatus::SlotOccupied, 0};
    return {CharacterCreateStatus::Failed, 0};
}

std::uint16_t ClientCreateError(CharacterCreateStatus status) noexcept {
    switch (status) {
    case CharacterCreateStatus::InvalidClass:
        return 131;
    case CharacterCreateStatus::NameTaken:
        return 132;
    case CharacterCreateStatus::SlotOccupied:
        return 133;
    default:
        return 130;
    }
}

}
