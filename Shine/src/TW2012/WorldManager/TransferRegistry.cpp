#include "TW2012/WorldManager/TransferRegistry.h"

#include <algorithm>

namespace Shine::TW2012::WorldManager {
using namespace Protocol::TW2012;

bool TransferRegistry::Matches(
    const WillLoginRequest& stored,
    const LoginWorldRequest& request) noexcept {
    return stored.userId == request.userId &&
           stored.validation == request.validation;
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
    const auto slot = FoldTransferValidation(request.validation);
    if (slot >= kWorldTransferSlotCount) return std::nullopt;

    std::lock_guard lock(mutex_);
    const auto& stored = transfers_[slot];
    if (!stored || !Matches(*stored, request)) return std::nullopt;
    return stored->userNo;
}

std::optional<std::uint32_t> TransferRegistry::Consume(
    const LoginWorldRequest& request) {
    const auto slot = FoldTransferValidation(request.validation);
    if (slot >= kWorldTransferSlotCount) return std::nullopt;

    std::lock_guard lock(mutex_);
    auto& stored = transfers_[slot];
    if (!stored || !Matches(*stored, request)) return std::nullopt;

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
