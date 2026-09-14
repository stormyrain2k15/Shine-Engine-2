#pragma once

#include "Protocol/TW2012/LoginPackets.h"

#include <array>
#include <cstdint>
#include <mutex>
#include <optional>

namespace Shine::TW2012::WorldManager {

class TransferRegistry {
public:
    bool Add(const Protocol::TW2012::WillLoginRequest& request);
    [[nodiscard]] std::optional<std::uint32_t> Find(
        const Protocol::TW2012::LoginWorldRequest& request) const;
    [[nodiscard]] std::optional<std::uint32_t> Consume(
        const Protocol::TW2012::LoginWorldRequest& request);
    [[nodiscard]] std::optional<std::uint32_t> ConsumeLegacy(
        const std::array<Byte, 16>& userId,
        std::uint16_t token);
    [[nodiscard]] std::size_t size() const;

private:
    static bool Matches(
        const Protocol::TW2012::WillLoginRequest& stored,
        const Protocol::TW2012::LoginWorldRequest& request) noexcept;
    static bool MatchesLegacy(
        const Protocol::TW2012::WillLoginRequest& stored,
        const std::array<Byte, 16>& userId,
        std::uint16_t token) noexcept;

    mutable std::mutex mutex_;
    std::array<
        std::optional<Protocol::TW2012::WillLoginRequest>,
        Protocol::TW2012::kWorldTransferSlotCount> transfers_{};
};

}
