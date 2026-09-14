#include "TW2012/WorldManager/TransferRegistry.h"

#include <algorithm>

namespace Shine::TW2012::WorldManager {
using namespace Protocol::TW2012;

namespace {
bool IsLegacyTokenRequest(const LoginWorldRequest& request) noexcept {
    if (request.validation[2] != static_cast<Byte>('V') ||
        request.validation[3] != static_cast<Byte>('2') ||
        request.validation[62] != static_cast<Byte>('V') ||
        request.validation[63] != static_cast<Byte>('2')) {
        return false;
    }
    return std::all_of(
        request.validation.begin() + 4,
        request.validation.begin() + 62,
        [](Byte value) { return value == 0; });
}

std::uint16_t LegacyToken(const LoginWorldRequest& request) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(request.validation[0]) |
        (static_cast<std::uint16_t>(request.validation[1]) << 8U));
}

std::array<Byte, 16> LegacyUserId(const LoginWorldRequest& request) noexcept {
    std::array<Byte, 16> userId{};
    std::copy_n(request.userId.begin(), userId.size(), userId.begin());
    return userId;
}
}

bool TransferRegistry::Matches(
    const WillLoginRequest& stored,
    const LoginWorldRequest& request) noexcept {
    return stored.userId == request.userId &&
           stored.validation == request.validation;
}

bool TransferRegistry::MatchesLegacy(
    const WillLoginRequest& stored,
    const std::array<Byte, 16>& userId,
    std::uint16_t token) noexcept {
    if (FoldTransferValidation(stored.validation) != token) return false;
    return std::equal(userId.begin(), userId.end(), stored.userId.begin());
}

bool TransferRegistry::Add(const WillLoginRequest& request) {
    if (request.userNo == 0) return false;
    const auto slot = FoldTransferValidation(request.validation);
    if (slot >= kWorldTransferSlotCount) return false;

    std::lock_guard lock(mutex_);
    transfers_[slot] = request;
    return true;
}

std::optional<std::uint32_t> TransferRegistry::Find(
    const LoginWorldRequest& request) const {
    if (IsLegacyTokenRequest(request)) {
        const auto token = LegacyToken(request);
        if (token >= kWorldTransferSlotCount) return std::nullopt;
        const auto userId = LegacyUserId(request);
        std::lock_guard lock(mutex_);
        const auto& stored = transfers_[token];
        if (!stored || !MatchesLegacy(*stored, userId, token)) return std::nullopt;
        return stored->userNo;
    }

    const auto slot = FoldTransferValidation(request.validation);
    if (slot >= kWorldTransferSlotCount) return std::nullopt;

    std::lock_guard lock(mutex_);
    const auto& stored = transfers_[slot];
    if (!stored || !Matches(*stored, request)) return std::nullopt;
    return stored->userNo;
}

std::optional<std::uint32_t> TransferRegistry::Consume(
    const LoginWorldRequest& request) {
    if (IsLegacyTokenRequest(request)) {
        return ConsumeLegacy(LegacyUserId(request), LegacyToken(request));
    }

    const auto slot = FoldTransferValidation(request.validation);
    if (slot >= kWorldTransferSlotCount) return std::nullopt;

    std::lock_guard lock(mutex_);
    auto& stored = transfers_[slot];
    if (!stored || !Matches(*stored, request)) return std::nullopt;

    const auto userNo = stored->userNo;
    stored.reset();
    return userNo;
}

std::optional<std::uint32_t> TransferRegistry::ConsumeLegacy(
    const std::array<Byte, 16>& userId,
    std::uint16_t token) {
    if (token >= kWorldTransferSlotCount) return std::nullopt;

    std::lock_guard lock(mutex_);
    auto& stored = transfers_[token];
    if (!stored || !MatchesLegacy(*stored, userId, token)) return std::nullopt;

    const auto userNo = stored->userNo;
    stored.reset();
    return userNo;
}

std::size_t TransferRegistry::size() const {
    std::lock_guard lock(mutex_);
    return static_cast<std::size_t>(std::count_if(
        transfers_.begin(), transfers_.end(),
        [](const auto& transfer) { return transfer.has_value(); }));
}

}
