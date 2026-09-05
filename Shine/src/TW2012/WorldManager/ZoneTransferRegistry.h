#pragma once

#include "Common/Bytes.h"

#include <array>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>

namespace Shine::TW2012::WorldManager {

struct ZoneTransferRegistration {
    std::uint32_t accountId{};
    std::int32_t charNo{};
    std::array<Byte, 16> characterId{};
    std::uint16_t worldManagerHandle{};
    std::uint16_t playerHandle{};
    std::uint32_t userRegistrationNumber{};
    std::uint32_t characterRegistrationNumber{};
};

class ZoneTransferRegistry {
public:
    bool Prepare(
        std::uint32_t accountId,
        std::int32_t charNo,
        const std::array<Byte, 16>& characterId);

    [[nodiscard]] std::optional<ZoneTransferRegistration> Register(
        const std::array<Byte, 16>& characterId,
        std::uint16_t worldManagerHandle,
        std::uint16_t playerHandle);

    [[nodiscard]] std::optional<ZoneTransferRegistration> ValidateCharacterDataRequest(
        std::uint32_t characterRegistrationNumber,
        const std::array<Byte, 16>& characterId,
        std::uint16_t playerHandle) const;

private:
    struct PreparedTransfer {
        std::uint32_t accountId{};
        std::int32_t charNo{};
    };

    [[nodiscard]] std::uint32_t NextRegistrationNumber();

    mutable std::mutex mutex_;
    std::map<std::array<Byte, 16>, PreparedTransfer> prepared_;
    std::map<std::uint32_t, ZoneTransferRegistration> active_;
    std::uint32_t nextRegistrationNumber_{1};
};

}
