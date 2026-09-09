#pragma once

#include "Common/Result.h"
#include "Protocol/TW2012/ItemDbPackets.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace Shine::TW2012::Zone {

class PlayerInventoryState {
public:
    PlayerInventoryState(
        std::uint16_t playerHandle,
        std::uint32_t characterRegistrationNumber,
        std::uint32_t userRegistrationNumber);

    [[nodiscard]] Result<bool> Apply(
        const Protocol::TW2012::RoutedCharacterItemCommand& command);

    [[nodiscard]] Result<Protocol::TW2012::CharacterItemPacketRecord> CommitRelocate(
        std::uint16_t sourceLocation,
        std::uint16_t destinationLocation);

    [[nodiscard]] const Protocol::TW2012::CharacterItemPacketRecord* Find(
        std::uint16_t location) const;

    [[nodiscard]] Result<std::uint32_t> OwnerForLocation(
        std::uint16_t location) const;

    [[nodiscard]] std::size_t size() const noexcept { return items_.size(); }
    void Clear() noexcept { items_.clear(); }

    [[nodiscard]] std::uint16_t playerHandle() const noexcept { return playerHandle_; }
    [[nodiscard]] std::uint32_t characterRegistrationNumber() const noexcept {
        return characterRegistrationNumber_;
    }
    [[nodiscard]] std::uint32_t userRegistrationNumber() const noexcept {
        return userRegistrationNumber_;
    }

private:
    std::uint16_t playerHandle_{};
    std::uint32_t characterRegistrationNumber_{};
    std::uint32_t userRegistrationNumber_{};
    std::unordered_map<std::uint16_t, Protocol::TW2012::CharacterItemPacketRecord> items_;
};

}
