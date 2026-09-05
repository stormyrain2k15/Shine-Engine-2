#include "TW2012/WorldManager/TransferRegistry.h"

#include "Protocol/TW2012/LoginPackets.h"

namespace Shine::TW2012::WorldManager {
namespace {
ByteVector CopyGuid(ByteView guid) {
    return ByteVector(guid.begin(), guid.end());
}
}

bool TransferRegistry::Add(std::uint32_t accountId, ByteView guid) {
    if (accountId == 0 || guid.size() != Protocol::TW2012::kWorldTransferGuidWidth) return false;
    std::lock_guard lock(mutex_);
    transfers_[CopyGuid(guid)] = accountId;
    return true;
}

std::optional<std::uint32_t> TransferRegistry::Find(ByteView guid) const {
    if (guid.size() != Protocol::TW2012::kWorldTransferGuidWidth) return std::nullopt;
    std::lock_guard lock(mutex_);
    const auto it = transfers_.find(CopyGuid(guid));
    if (it == transfers_.end()) return std::nullopt;
    return it->second;
}

std::optional<std::uint32_t> TransferRegistry::Consume(ByteView guid) {
    if (guid.size() != Protocol::TW2012::kWorldTransferGuidWidth) return std::nullopt;
    std::lock_guard lock(mutex_);
    const auto it = transfers_.find(CopyGuid(guid));
    if (it == transfers_.end()) return std::nullopt;
    const auto accountId = it->second;
    transfers_.erase(it);
    return accountId;
}

std::size_t TransferRegistry::size() const {
    std::lock_guard lock(mutex_);
    return transfers_.size();
}

}
