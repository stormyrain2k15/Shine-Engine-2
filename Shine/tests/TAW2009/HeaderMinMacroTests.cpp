#include <algorithm>

#define min(a, b) TAW_MIN_MACRO_MUST_NOT_EXPAND(a, b)
#include "Protocol/TAW2009/LoginPackets.h"
#undef min

int main() {
    const auto packed = Shine::Protocol::TAW2009::PackLoginUserId("test");
    return packed[0] == 't' && packed[1] == 'e' && packed[2] == 's' && packed[3] == 't'
        ? 0
        : 1;
}
