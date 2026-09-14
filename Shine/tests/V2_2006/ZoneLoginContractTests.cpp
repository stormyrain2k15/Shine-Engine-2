#include "Protocol/V2_2006/ZonePackets.h"

#include <cstdlib>
#include <string>

namespace {
void Check(bool value) {
    if (!value) std::abort();
}
}

int main() {
    using namespace Shine;
    using namespace Shine::Protocol::V2_2006;

    const ByteVector payload{
        0x01, 0x00,
        'a','q','u','a','2',0,0,0,0,0,0,0,0,0,0,0,
    };

    const auto parsed = ParseMapLoginRequest(payload);
    Check(parsed.ok());
    if (!parsed.ok()) return 1;
    Check(parsed.value().worldManagerHandle == 1);
    Check(parsed.value().characterIdText == "aqua2");
    Check(parsed.value().characterId[0] == static_cast<Byte>('a'));
    Check(parsed.value().characterId[4] == static_cast<Byte>('2'));
    Check(parsed.value().characterId[5] == 0);

    Check(!ParseMapLoginRequest(ByteVector(17, 0)).ok());
    Check(!ParseMapLoginRequest(ByteVector(19, 0)).ok());
    return 0;
}
