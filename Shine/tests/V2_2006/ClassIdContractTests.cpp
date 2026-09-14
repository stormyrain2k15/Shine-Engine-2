#include "Protocol/V2_2006/ZonePackets.h"

#include <cstdint>
#include <iostream>

int main() {
    using Shine::Protocol::V2_2006::TranslateClassIdToLegacy;

    struct Case {
        std::uint8_t later;
        std::uint8_t legacy;
    };

    constexpr Case cases[] = {
        {1, 1}, {5, 5},
        {6, 8}, {10, 12},
        {11, 15}, {15, 19},
        {16, 22}, {19, 25}, {20, 26},
    };

    for (const auto& test : cases) {
        const auto mapped = TranslateClassIdToLegacy(test.later);
        if (!mapped.has_value() || *mapped != test.legacy) {
            std::cerr << "class mapping failed later=" << static_cast<unsigned>(test.later)
                      << " expected=" << static_cast<unsigned>(test.legacy) << '\n';
            return 1;
        }
    }

    for (std::uint8_t later = 21; later <= 25; ++later) {
        if (TranslateClassIdToLegacy(later).has_value()) {
            std::cerr << "2006 must reject later-only class="
                      << static_cast<unsigned>(later) << '\n';
            return 1;
        }
    }

    std::cout << "Shine V2 2006 class-ID contract passed\n";
    return 0;
}
