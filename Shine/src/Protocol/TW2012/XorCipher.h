#pragma once

#include "Common/Bytes.h"

#include <cstddef>
#include <cstdint>

namespace Shine::Protocol::TW2012 {

class XorCipher {
public:
    static constexpr std::size_t kTableSize = 499;

    explicit XorCipher(std::uint16_t initialPosition);

    void Apply(MutableByteView bytes) noexcept;
    [[nodiscard]] std::uint16_t position() const noexcept { return position_; }

private:
    std::uint16_t position_{};
};

}
