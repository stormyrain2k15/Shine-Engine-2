#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/TW2012/XorCipher.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace Shine::Protocol::TW2012 {

class RetailZoneOracleBridge {
public:
    RetailZoneOracleBridge(
        std::uint16_t xorPosition,
        std::array<Byte, kMapLoginChecksumSize> replacementChecksums);

    [[nodiscard]] Result<ByteVector> Push(ByteView bytes);
    [[nodiscard]] std::size_t rewritten_map_login_count() const noexcept {
        return rewrittenMapLoginCount_;
    }

private:
    XorCipher decryptCipher_;
    XorCipher encryptCipher_;
    std::array<Byte, kMapLoginChecksumSize> replacementChecksums_{};
    ByteVector pending_;
    std::size_t rewrittenMapLoginCount_{};
};

}
