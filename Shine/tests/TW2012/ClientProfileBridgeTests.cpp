#include "TestSupport.h"
#include "Protocol/TW2012/Opcodes.h"
#include "TW2012/WorldManager/ClientProfileBridge.h"

#include <algorithm>

int main() {
    using namespace Shine;
    using namespace Shine::Protocol::TW2012;
    using namespace Shine::TW2012::WorldManager;

    CHECK(LoginWorldRequestOpcode(ClientProfile::TW2012) == kLoginWorldRequest.wire);
    CHECK(LoginWorldRequestOpcode(ClientProfile::BrightKingdom2006) == kLoginWorldRequest.wire);
    CHECK(LoginWorldRequestOpcode(ClientProfile::Shine2005) == 0x0C0D);

    CHECK(LoginWorldAckOpcode(ClientProfile::TW2012) == kLoginWorldAck.wire);
    CHECK(LoginWorldAckOpcode(ClientProfile::BrightKingdom2006) == kLoginWorldAck.wire);
    CHECK(LoginWorldAckOpcode(ClientProfile::Shine2005) == 0x0C12);

    CHECK(IsLoginWorldRequest(ClientProfile::TW2012, kLoginWorldRequest.wire));
    CHECK(!IsLoginWorldRequest(ClientProfile::TW2012, 0x0C0D));
    CHECK(IsLoginWorldRequest(ClientProfile::BrightKingdom2006, kLoginWorldRequest.wire));
    CHECK(!IsLoginWorldRequest(ClientProfile::BrightKingdom2006, 0x0C0D));
    CHECK(IsLoginWorldRequest(ClientProfile::Shine2005, 0x0C0D));
    CHECK(!IsLoginWorldRequest(ClientProfile::Shine2005, kLoginWorldRequest.wire));

    ByteVector internal(3 + 0x7D, 0);
    internal[2] = 1;
    const auto equipmentBegin = internal.begin() + 3 + 0x30;
    const auto equipmentEnd = internal.begin() + 3 + 0x5B;
    std::fill(equipmentBegin, equipmentEnd, 0xFF);

    auto tw = AdaptRosterForClient(ClientProfile::TW2012, internal);
    CHECK(tw.ok());
    if (tw.ok()) {
        CHECK(tw.value() == internal);
        CHECK(tw.value().size() == 128);
    }

    auto bk = AdaptRosterForClient(ClientProfile::BrightKingdom2006, internal);
    CHECK(bk.ok());
    if (bk.ok()) CHECK(bk.value().size() == 122);

    auto shine = AdaptRosterForClient(ClientProfile::Shine2005, internal);
    CHECK(shine.ok());
    if (shine.ok()) CHECK(shine.value().size() == 94);

    auto longName = internal;
    longName[3 + 0x14] = 'X';
    CHECK(!AdaptRosterForClient(ClientProfile::BrightKingdom2006, longName).ok());
    CHECK(!AdaptRosterForClient(ClientProfile::Shine2005, longName).ok());

    return FinishTests("TW2012ClientProfileBridgeTests");
}
