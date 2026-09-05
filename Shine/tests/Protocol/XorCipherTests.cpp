#include "TestSupport.h"
#include "Protocol/TW2012/XorCipher.h"

#include <stdexcept>

using namespace Shine;
using namespace Shine::Protocol::TW2012;

int main() {
    {
        ByteVector bytes{0x3D,0x0C,0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4A};
        const ByteVector expected{0x0D,0x8B,0xCF,0x12,0x5C,0x6B,0x94,0x4A,0xF3,0xB5,0x43,0xF6};
        XorCipher cipher(291);
        cipher.Apply(bytes);
        CHECK(bytes == expected);
        CHECK(cipher.position() == 303);
    }

    {
        ByteVector whole{0x3D,0x0C,0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4A};
        ByteVector split = whole;
        XorCipher one(291);
        XorCipher two(291);
        one.Apply(whole);
        two.Apply(MutableByteView(split.data(), 5));
        two.Apply(MutableByteView(split.data() + 5, split.size() - 5));
        CHECK(split == whole);
        CHECK(two.position() == one.position());
    }

    {
        ByteVector bytes{0x00, 0x00, 0x00};
        XorCipher cipher(498);
        cipher.Apply(bytes);
        CHECK(cipher.position() == 2);
    }

    {
        bool threw = false;
        try { [[maybe_unused]] XorCipher bad(499); }
        catch (const std::out_of_range&) { threw = true; }
        CHECK(threw);
    }

    return FinishTests("XorCipherTests");
}
