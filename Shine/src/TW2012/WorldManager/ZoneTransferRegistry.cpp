#include "TW2012/WorldManager/ZoneTransferRegistry.h"

#include <algorithm>

namespace Shine::TW2012::WorldManager {
namespace {

bool HasCharacterId(const std::array<Byte, 16>& characterId) {
    return std::any_of(characterId.begin(), characterId.end(), [](Byte value) { return value != 0; });
}

}

bool ZoneTransferRegistry::Prepare(
    std::uint32_t accountId,
    std::int32_t charNo,
    const std::array<Byte, 16>& characterId,
    std::uint16_t worldManagerHandle) {
    if (accountId == 0 || charNo <= 0 || !HasCharacterId(characterId) || worldManagerHandle == 0) {
        return false;
    }

    std::scoped_lock lock(mutex_);
    auto [it, inserted] = prepared_.emplace(
        characterId,
        PreparedTransfer{
            .accountId = accountId,
            .charNo = charNo,
            .worldManagerHandle = worldManagerHandle,
        });
    if (!inserted) {
        it->second = PreparedTransfer{
            .accountId = accountId,
            .charNo = charNo,
            .worldManagerHandle = worldManagerHandle,
        };
    }
    return true;
}

std::optional<ZoneTransferRegistration> ZoneTransferRegistry::Register(
    const std::array<Byte, 16>& characterId,
    std::uint16_t worldManagerHandle,
    std::uint16_t playerHandle) {
    std::scoped_lock lock(mutex_);
    const auto prepared = prepared_.find(characterId);
    if (prepared == prepared_.end()) return std::nullopt;
    if (worldManagerHandle == 0 || prepared->second.worldManagerHandle != worldManagerHandle) {
        return std::nullopt;
    }

    ZoneTransferRegistration registration;
    registration.accountId = prepared->second.accountId;
    registration.charNo = prepared->second.charNo;
    registration.characterId = characterId;
    registration.worldManagerHandle = worldManagerHandle;
    registration.playerHandle = playerHandle;

    // Successful TW2012 retail handoff returned userReg=accountId and
    // charReg=charNo (Aqua: account 6, charNo 25 => 6 / 25). These values
    // are identities already owned by WM/Character, not Zone-local counters.
    registration.userRegistrationNumber = registration.accountId;
    registration.characterRegistrationNumber =
        static_cast<std::uint32_t>(registration.charNo);

    active_[registration.characterRegistrationNumber] = registration;
    prepared_.erase(prepared);
    return registration;
}

std::optional<ZoneTransferRegistration> ZoneTransferRegistry::ValidateCharacterDataRequest(
    std::uint32_t characterRegistrationNumber,
    const std::array<Byte, 16>& characterId,
    std::uint16_t playerHandle) const {
    std::scoped_lock lock(mutex_);
    const auto active = active_.find(characterRegistrationNumber);
    if (active == active_.end()) return std::nullopt;
    if (active->second.characterId != characterId || active->second.playerHandle != playerHandle) {
        return std::nullopt;
    }
    return active->second;
}

}
