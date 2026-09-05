#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/S2SPackets.h"

int main() {
    using namespace Shine;
    using namespace Shine::Protocol;
    using namespace Shine::Protocol::TW2012;

    CHECK(kAvatarCreateDataRequest.wire == 0x1402);
    CHECK(kAvatarCreateDataFailAck.wire == 0x1403);
    CHECK(kAvatarCreateDataSuccessAck.wire == 0x1405);

    AvatarCreateRequest stormy;
    stormy.slot = 0;
    stormy.name = "Stormy";
    stormy.race = 1;
    stormy.classId = 16;
    stormy.gender = 0;
    stormy.hair = 0;
    stormy.hairColor = 0;
    stormy.face = 1;

    AvatarCreateDataRequest request;
    request.sessionHandle = 0;
    request.accountId = 6;
    request.createWorld = 0;
    request.adminLevel = 0;
    request.clientData = stormy;

    const auto requestPayload = EncodeAvatarCreateDataRequest(request);
    CHECK(requestPayload.ok());
    if (requestPayload.ok()) {
        CHECK(requestPayload.value() == ByteVector({
            0x00,0x00,
            0x06,0x00,0x00,0x00,
            0x00,
            0x00,
            0x00,0x53,0x74,0x6F,0x72,0x6D,0x79,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
            0x41,0x00,0x00,0x01
        }));

        const auto frame = EncodeFrame(Frame{kAvatarCreateDataRequest.wire, requestPayload.value()});
        CHECK(frame.ok());
        if (frame.ok()) {
            CHECK(frame.value() == ByteVector({
                0x1F,0x02,0x14,
                0x00,0x00,
                0x06,0x00,0x00,0x00,
                0x00,
                0x00,
                0x00,0x53,0x74,0x6F,0x72,0x6D,0x79,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                0x41,0x00,0x00,0x01
            }));
        }

        const auto decoded = DecodeAvatarCreateDataRequest(requestPayload.value());
        CHECK(decoded.ok());
        if (decoded.ok()) {
            CHECK(decoded.value().sessionHandle == 0);
            CHECK(decoded.value().accountId == 6);
            CHECK(decoded.value().createWorld == 0);
            CHECK(decoded.value().adminLevel == 0);
            CHECK(decoded.value().clientData.slot == 0);
            CHECK(decoded.value().clientData.name == "Stormy");
            CHECK(decoded.value().clientData.race == 1);
            CHECK(decoded.value().clientData.classId == 16);
            CHECK(decoded.value().clientData.face == 1);
        }
    }

    CHECK(!DecodeAvatarCreateDataRequest(ByteVector(28, 0)).ok());
    CHECK(!DecodeAvatarCreateDataRequest(ByteVector(30, 0)).ok());

    const auto failure = EncodeAvatarCreateDataFailure(0x1234, "Stormy", 0x0182);
    CHECK(failure.ok());
    if (failure.ok()) {
        CHECK(failure.value() == ByteVector({
            0x34,0x12,
            0x53,0x74,0x6F,0x72,0x6D,0x79,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
            0x82,0x01
        }));
        const auto decodedFailure = DecodeAvatarCreateDataFailure(failure.value());
        CHECK(decodedFailure.ok());
        if (decodedFailure.ok()) {
            CHECK(decodedFailure.value().sessionHandle == 0x1234);
            CHECK(decodedFailure.value().name == "Stormy");
            CHECK(decodedFailure.value().error == 0x0182);
        }
    }
    CHECK(!EncodeAvatarCreateDataFailure(0, "ThisNameIsWayTooLong", 0x0181).ok());

    AvatarInformation avatar;
    avatar.charNo = 77;
    avatar.name = "Stormy";
    avatar.level = 1;
    avatar.slot = 0;
    avatar.map = "Rou";
    avatar.loginZone = "Rou";
    avatar.race = 1;
    avatar.classId = 16;
    avatar.gender = 0;
    avatar.hair = 0;
    avatar.hairColor = 0;
    avatar.face = 1;

    const auto success = EncodeAvatarCreateDataSuccess(0x1234, avatar);
    CHECK(success.ok());
    if (success.ok()) {
        CHECK(success.value().size() == 128);
        CHECK(success.value()[0] == 0x34);
        CHECK(success.value()[1] == 0x12);
        CHECK(success.value()[2] == 1);
        const auto info = ValidateAvatarCreateDataSuccess(success.value());
        CHECK(info.ok());
        if (info.ok()) {
            CHECK(info.value().sessionHandle == 0x1234);
            CHECK(info.value().avatarCount == 1);
        }
        const auto frame = EncodeFrame(Frame{kAvatarCreateDataSuccessAck.wire, success.value()});
        CHECK(frame.ok());
        if (frame.ok()) {
            CHECK(frame.value().size() == 131);
            CHECK(frame.value()[0] == 0x82);
            CHECK(frame.value()[1] == 0x05);
            CHECK(frame.value()[2] == 0x14);
            CHECK(frame.value()[3] == 0x34);
            CHECK(frame.value()[4] == 0x12);
            CHECK(frame.value()[5] == 1);
        }
    }

    CHECK(!ValidateAvatarCreateDataSuccess(ByteVector(127, 0)).ok());

    CHECK(CharacterCreateDatabaseError(0) == 0x0181);
    CHECK(CharacterCreateDatabaseError(-1) == 0x0182);
    CHECK(CharacterCreateDatabaseError(-2) == 0x0183);
    CHECK(CharacterCreateDatabaseError(-3) == 0x0184);
    CHECK(CharacterCreateDatabaseError(-4) == 0x0181);

    return FinishTests("TW2012AvatarCreateS2SPacketTests");
}
