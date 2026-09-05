#include "TestSupport.h"
#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/WorldManager/AvatarCreateBridge.h"

int main() {
    using namespace Shine;
    using namespace Shine::Protocol;
    using namespace Shine::Protocol::TW2012;
    using namespace Shine::TW2012::WorldManager;

    const auto failurePayload = EncodeAvatarCreateDataFailure(0x1234, "Stormy", 0x0182);
    CHECK(failurePayload.ok());
    if (failurePayload.ok()) {
        const auto bridged = BuildClientAvatarCreateResponse(
            Frame{kAvatarCreateDataFailAck.wire, failurePayload.value()},
            0x1234,
            "Stormy");
        CHECK(bridged.ok());
        if (bridged.ok()) {
            CHECK(bridged.value().opcode == kAvatarCreateFailAck.wire);
            CHECK(bridged.value().payload == ByteVector({0x82, 0x01}));
        }

        CHECK(!BuildClientAvatarCreateResponse(
            Frame{kAvatarCreateDataFailAck.wire, failurePayload.value()},
            0x4321,
            "Stormy").ok());
        CHECK(!BuildClientAvatarCreateResponse(
            Frame{kAvatarCreateDataFailAck.wire, failurePayload.value()},
            0x1234,
            "NotStormy").ok());
    }

    AvatarInformation avatar;
    avatar.charNo = 77;
    avatar.name = "Stormy";
    avatar.level = 1;
    avatar.slot = 0;
    avatar.map = "RouN";
    avatar.loginZone = "RouN";
    avatar.x = 5979;
    avatar.y = 5276;
    avatar.race = 1;
    avatar.classId = 16;
    avatar.gender = 0;
    avatar.hair = 0;
    avatar.hairColor = 0;
    avatar.face = 1;

    const auto successPayload = EncodeAvatarCreateDataSuccess(0x1234, avatar);
    CHECK(successPayload.ok());
    if (successPayload.ok()) {
        const auto bridged = BuildClientAvatarCreateResponse(
            Frame{kAvatarCreateDataSuccessAck.wire, successPayload.value()},
            0x1234,
            "Stormy");
        CHECK(bridged.ok());
        if (bridged.ok()) {
            CHECK(bridged.value().opcode == kAvatarCreateSuccessAck.wire);
            CHECK(bridged.value().payload.size() == 126);
            CHECK(bridged.value().payload[0] == 1);
            CHECK(bridged.value().payload[1] == 77);
        }

        CHECK(!BuildClientAvatarCreateResponse(
            Frame{kAvatarCreateDataSuccessAck.wire, successPayload.value()},
            0x4321,
            "Stormy").ok());
    }

    CHECK(!BuildClientAvatarCreateResponse(
        Frame{kS2SHeartbeatAck.wire, {}},
        0x1234,
        "Stormy").ok());

    return FinishTests("TW2012AvatarCreateBridgeTests");
}
