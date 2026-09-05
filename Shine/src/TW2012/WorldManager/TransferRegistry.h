#pragma once

#include "Common/Bytes.h"

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>

namespace Shine::TW2012::WorldManager {

class TransferRegistry {
public:
    bool Add(std::uint32_t accountId, ByteView guid);
    [[nodiscard]] std::optional<std::uint32_t> Find(ByteView guid) const;
    [[nodiscard]] std::optional<std::uint32_t> Consume(ByteView guid);
    [[nodiscard]] std::size_t size() const;

private:
    mutable std::mutex mutex_;
    std::map<ByteVector, std::uint32_t> transfers_;
};

}
