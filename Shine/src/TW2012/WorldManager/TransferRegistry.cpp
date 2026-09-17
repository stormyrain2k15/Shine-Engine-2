#include "TW2012/WorldManager/TransferRegistry.h"

#include <algorithm>

namespace Shine::TW2012::WorldManager {
using namespace Protocol::TW2012;

void TransferRegistry::SetBK2006CompactEnabled(bool enabled) noexcept {
    std::lock_guard lock(mutex_);
    bk2006CompactEnabled_ = enabled;
    if (enabled) taw2009CompactEnabled_ = false;
}

void TransferRegistry::SetTAW2009CompactEnabled(bool enabled) noexcept {
    std::lock_guard lock(mutex_);
    taw2009CompactEnabled_ = enabled;
    if (enabled) bk2006CompactEnabled_ = false;
}

bool TransferRegistry::Matches(
    const WillLoginRequest& stored,
    const LoginWorldRequest& request) noexcept {
    return request.wireForm == LoginWorldWireForm::TW2012FullValidation &&
           stored.userId == request.userId &&
           stored.validation == request.validation;
}

bool TransferRegistry::MatchesBK2006Compact(
    const WillLoginRequest& stored,
    const LoginWorldRequest& request) noexcept {
    if (request.wireForm != LoginWorldWireForm::BK2006CompactSlot) return false;
    if (FoldTransferValidation(stored.validation) != request.transferSlot) return false;
    if (stored.userId[16] != 0 || stored.userId[17] != 0) return false;
    return std::equal(
        request.userId.begin(),
        request.userId.begin() + 16,
        stored.userId.begin());
}

bool TransferRegistry::MatchesTAW2009Compact(
    const WillLoginRequest& stored,
    const LoginWorldRequest& request) noexcept {
    if (request.wireForm != LoginWorldWireForm::TAW2009Validation) return false;
    if (FoldTransferValidation(stored.validation) != request.transferSlot) return false;
    return stored.userId == request.userId;
}

bool TransferRegistry::MatchesTAW2009(
    const WillLoginRequest& stored,
    const Protocol::TAW2009::LoginWorldRequest& request) noexcept {
    if (FoldTransferValidation(stored.validation) != request.validation) return false;
    return stored.userId == request.userId;
}

bool TransferRegistry::MatchesShine2005(
    const WillLoginRequest& stored,
    const Protocol::Shine2005::LoginWorldRequest& request) noexcept {
    if (stored.clientHandle != request.clientHandle) return false;
    if (stored.userId[16] != 0 || stored.userId[17] != 0) return false;
    return std::equal(request.userId.begin(), request.userId.end(), stored.userId.begin());
}

bool TransferRegistry::MatchesAra2016(
    const Protocol::Ara2016::WillLoginRequest& stored,
    const Protocol::Ara2016::LoginWorldRequest& request) noexcept {
    return stored.userId == request.userId && stored.validation == request.validation;
}

bool TransferRegistry::Add(const WillLoginRequest& request) {
    if (request.userNo == 0) return false;
    const auto slot = FoldTransferValidation(request.validation);
    if (slot >= kWorldTransferSlotCount) return false;

    std::lock_guard lock(mutex_);
    transfers_[slot] = request;
    return true;
}

bool TransferRegistry::Add(const Protocol::Ara2016::WillLoginRequest& request) {
    if (request.userNo == 0) return false;
    const auto slot = FoldTransferValidation(request.validation);
    if (slot >= kWorldTransferSlotCount) return false;

    std::lock_guard lock(mutex_);
    araTransfers_[slot] = request;
    return true;
}

std::optional<std::uint32_t> TransferRegistry::Find(
    const LoginWorldRequest& request) const {
    if (request.wireForm != LoginWorldWireForm::TW2012FullValidation) {
        return std::nullopt;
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
    if (request.wireForm == LoginWorldWireForm::TAW2009Validation) {
        if (!taw2009CompactEnabled_ || request.transferSlot >= kWorldTransferSlotCount) {
            return std::nullopt;
        }
        std::lock_guard lock(mutex_);
        auto& stored = transfers_[request.transferSlot];
        if (!stored || !MatchesTAW2009Compact(*stored, request)) return std::nullopt;
        const auto userNo = stored->userNo;
        stored.reset();
        return userNo;
    }

    if (request.wireForm == LoginWorldWireForm::BK2006CompactSlot) {
        if (!bk2006CompactEnabled_ || request.transferSlot >= kWorldTransferSlotCount) {
            return std::nullopt;
        }
        std::lock_guard lock(mutex_);
        auto& stored = transfers_[request.transferSlot];
        if (!stored || !MatchesBK2006Compact(*stored, request)) return std::nullopt;

        const auto userNo = stored->userNo;
        stored.reset();
        return userNo;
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

std::optional<std::uint32_t> TransferRegistry::Consume(
    const Protocol::TAW2009::LoginWorldRequest& request) {
    if (request.validation >= kWorldTransferSlotCount) return std::nullopt;

    std::lock_guard lock(mutex_);
    auto& stored = transfers_[request.validation];
    if (!stored || !MatchesTAW2009(*stored, request)) return std::nullopt;

    const auto userNo = stored->userNo;
    stored.reset();
    return userNo;
}

std::optional<std::uint32_t> TransferRegistry::Consume(
    const Protocol::Shine2005::LoginWorldRequest& request) {
    std::lock_guard lock(mutex_);
    for (auto& stored : transfers_) {
        if (!stored || !MatchesShine2005(*stored, request)) continue;

        const auto userNo = stored->userNo;
        stored.reset();
        return userNo;
    }
    return std::nullopt;
}

std::optional<std::uint32_t> TransferRegistry::Consume(
    const Protocol::Ara2016::LoginWorldRequest& request) {
    const auto slot = FoldTransferValidation(request.validation);
    if (slot >= kWorldTransferSlotCount) return std::nullopt;

    std::lock_guard lock(mutex_);
    const auto stored = araTransfers_.find(slot);
    if (stored == araTransfers_.end() || !MatchesAra2016(stored->second, request)) {
        return std::nullopt;
    }

    const auto userNo = stored->second.userNo;
    araTransfers_.erase(stored);
    return userNo;
}

std::size_t TransferRegistry::size() const {
    std::lock_guard lock(mutex_);
    const auto legacy = static_cast<std::size_t>(std::count_if(
        transfers_.begin(), transfers_.end(),
        [](const auto& transfer) { return transfer.has_value(); }));
    return legacy + araTransfers_.size();
}

}
