#include "TW2012/Zone/PlayerInventoryState.h"

namespace Shine::TW2012::Zone {

PlayerInventoryState::PlayerInventoryState(
    std::uint16_t playerHandle,
    std::uint32_t characterRegistrationNumber,
    std::uint32_t userRegistrationNumber)
    : playerHandle_(playerHandle),
      characterRegistrationNumber_(characterRegistrationNumber),
      userRegistrationNumber_(userRegistrationNumber) {}

Result<bool> PlayerInventoryState::Apply(
    const Protocol::TW2012::RoutedCharacterItemCommand& command) {
    if (command.route.playerHandle != playerHandle_) {
        return Result<bool>::Failure(
            "TW2012 Character item command player handle does not match Zone inventory state");
    }
    if (command.route.registrationNumber != characterRegistrationNumber_) {
        return Result<bool>::Failure(
            "TW2012 Character item command registration number does not match Zone inventory state");
    }

    for (const auto& item : command.items) {
        if (item.itemRegistrationNumber == 0U || item.itemId == 0U) {
            return Result<bool>::Failure(
                "TW2012 Character item command contains invalid durable item identity");
        }
        items_[item.location] = item;
    }
    return Result<bool>::Success(true);
}

Result<Protocol::TW2012::CharacterItemPacketRecord> PlayerInventoryState::CommitRelocate(
    std::uint16_t sourceLocation,
    std::uint16_t destinationLocation) {
    if (sourceLocation == destinationLocation) {
        return Result<Protocol::TW2012::CharacterItemPacketRecord>::Failure(
            "TW2012 inventory relocation source and destination are identical");
    }

    const auto source = items_.find(sourceLocation);
    if (source == items_.end()) {
        return Result<Protocol::TW2012::CharacterItemPacketRecord>::Failure(
            "TW2012 inventory relocation source is not present in Zone cache");
    }
    if (items_.find(destinationLocation) != items_.end()) {
        return Result<Protocol::TW2012::CharacterItemPacketRecord>::Failure(
            "TW2012 inventory relocation destination is occupied in Zone cache");
    }

    auto moved = source->second;
    moved.location = destinationLocation;
    items_.erase(source);
    items_.emplace(destinationLocation, moved);
    return Result<Protocol::TW2012::CharacterItemPacketRecord>::Success(std::move(moved));
}

const Protocol::TW2012::CharacterItemPacketRecord* PlayerInventoryState::Find(
    std::uint16_t location) const {
    const auto it = items_.find(location);
    if (it == items_.end()) return nullptr;
    return &it->second;
}

Result<std::uint32_t> PlayerInventoryState::OwnerForLocation(
    std::uint16_t location) const {
    const auto storageType = Protocol::TW2012::ItemStorageType(location);
    if (storageType == 9U) {
        return Result<std::uint32_t>::Success(characterRegistrationNumber_);
    }
    if (storageType == 6U) {
        return Result<std::uint32_t>::Success(userRegistrationNumber_);
    }
    return Result<std::uint32_t>::Failure(
        "TW2012 item location owner is not proven for storage type " +
        std::to_string(storageType));
}

}
