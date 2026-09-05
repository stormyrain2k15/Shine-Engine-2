#include "TestSupport.h"
#include "Protocol/TW2012/Opcodes.h"

using namespace Shine::Protocol::TW2012;

int main() {
    CHECK(ComposeWireOpcode(0x0301) == 0x0C01);
    CHECK(ComposeWireOpcode(0x033D) == 0x0C3D);
    CHECK(ComposeWireOpcode(0x0207) == 0x0807);
    CHECK(kVersionRequest.wire == 0x0C01);
    CHECK(kTwLoginRequest.wire == 0x0C3D);
    CHECK(kSeedAck.wire == 0x0807);
    CHECK(kLoginAck.wire == 0x0C0A);
    CHECK(kLoginFailAck.wire == 0x0C09);
    CHECK(kWorldSelectRequest.normalized == 0x030B);
    CHECK(kWorldSelectRequest.wire == 0x0C0B);
    CHECK(kWorldSelectAck.normalized == 0x030C);
    CHECK(kWorldSelectAck.wire == 0x0C0C);
    CHECK(kVersionAllowedAck.normalized == 0x0303);
    CHECK(kVersionAllowedAck.wire == 0x0C03);
    CHECK(kXTrapRequest.wire == 0x0C04);
    CHECK(kXTrapAck.wire == 0x0C05);
    CHECK(kWorldStatusRequest.wire == 0x0C1B);
    CHECK(kWorldStatusAck.wire == 0x0C1C);
    return FinishTests("TW2012OpcodeTests");
}
