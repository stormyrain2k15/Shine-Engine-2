#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/S2SPackets.h"

int main() {
    using namespace Shine;
    using namespace Shine::Protocol;
    using namespace Shine::Protocol::TW2012;

    CHECK(kS2SConnectionReady.wire == 0x0801);
    CHECK(kS2SConnectionRequest.wire == 0x0802);
    CHECK(kS2SConnectionAck.wire == 0x0803);
    CHECK(kS2SHeartbeatRequest.wire == 0x0804);
    CHECK(kS2SHeartbeatAck.wire == 0x0805);
    CHECK(kUserAvatarListRequest.wire == 0x0C12);
    CHECK(kUserAvatarInfoAck.wire == 0x0C13);
    CHECK(kGuildDbAllRequest.wire == 0x7456);
    CHECK(kGuildDbAllAck.wire == 0x7457);
    const auto guildAllOpaque = DecodeGuildDbAllRequest(ByteVector({0x30}));
    CHECK(guildAllOpaque.ok());
    if (guildAllOpaque.ok()) CHECK(guildAllOpaque.value() == 0x30);
    CHECK(!DecodeGuildDbAllRequest(ByteVector({})).ok());
    CHECK(EncodeGuildDbAllEmptySuccess() == ByteVector({0x41, 0x0C, 0x03, 0x00, 0x00}));

    const auto guildEmptyFrame = EncodeFrame(Frame{kGuildDbAllAck.wire, EncodeGuildDbAllEmptySuccess()});
    CHECK(guildEmptyFrame.ok());
    if (guildEmptyFrame.ok()) {
        CHECK(guildEmptyFrame.value() == ByteVector({
            0x07, 0x57, 0x74, 0x41, 0x0C, 0x03, 0x00, 0x00}));
    }

    CHECK(kGuildDbTokenAllRequest.wire == 0x74BC);
    CHECK(kGuildDbTokenAllAck.wire == 0x74BD);
    const auto guildTokenOpaque = DecodeGuildDbTokenAllRequest(ByteVector({0xA5}));
    CHECK(guildTokenOpaque.ok());
    if (guildTokenOpaque.ok()) CHECK(guildTokenOpaque.value() == 0xA5);
    CHECK(!DecodeGuildDbTokenAllRequest(ByteVector({0x00, 0x00})).ok());
    CHECK(EncodeGuildDbTokenAllEmptySuccess() == ByteVector({0x41, 0x0C, 0x03, 0x00, 0x00}));

    const auto guildTokenEmptyFrame = EncodeFrame(Frame{
        kGuildDbTokenAllAck.wire,
        EncodeGuildDbTokenAllEmptySuccess()});
    CHECK(guildTokenEmptyFrame.ok());
    if (guildTokenEmptyFrame.ok()) {
        CHECK(guildTokenEmptyFrame.value() == ByteVector({
            0x07, 0xBD, 0x74, 0x41, 0x0C, 0x03, 0x00, 0x00}));
    }

    CHECK(kGuildTournamentDbGetRequest.wire == 0x7485);
    CHECK(kGuildTournamentDbGetAck.wire == 0x7486);
    CHECK(kGuildTournamentDbGetAckPayloadSize == 204);

    const ByteVector tournamentRequestPayload{0x4E, 0x4E, 0x45, 0x43};
    const auto tournamentRequest = DecodeGuildTournamentDbGetRequest(tournamentRequestPayload);
    CHECK(tournamentRequest.ok());
    if (tournamentRequest.ok()) {
        CHECK(tournamentRequest.value() == 0x43454E4Eu);
    }
    CHECK(!DecodeGuildTournamentDbGetRequest(ByteVector({0x00, 0x00, 0x00})).ok());

    const auto tournamentEmpty = EncodeGuildTournamentDbGetEmptySuccess();
    CHECK(tournamentEmpty.size() == kGuildTournamentDbGetAckPayloadSize);
    if (tournamentEmpty.size() == kGuildTournamentDbGetAckPayloadSize) {
        CHECK(tournamentEmpty[0] == 0x40);
        CHECK(tournamentEmpty[1] == 0x0D);
        for (std::size_t i = 2; i < tournamentEmpty.size(); ++i) {
            CHECK(tournamentEmpty[i] == 0x00);
        }
    }

    const auto tournamentEmptyFrame = EncodeFrame(Frame{
        kGuildTournamentDbGetAck.wire,
        tournamentEmpty});
    CHECK(tournamentEmptyFrame.ok());
    if (tournamentEmptyFrame.ok()) {
        CHECK(tournamentEmptyFrame.value().size() == 207);
        CHECK(tournamentEmptyFrame.value()[0] == 0xCE);
        CHECK(tournamentEmptyFrame.value()[1] == 0x86);
        CHECK(tournamentEmptyFrame.value()[2] == 0x74);
        CHECK(tournamentEmptyFrame.value()[3] == 0x40);
        CHECK(tournamentEmptyFrame.value()[4] == 0x0D);
    }

    CHECK(kGuildTournamentEnterListDbGetRequest.wire == 0x74F6);
    CHECK(kGuildTournamentEnterListDbGetAck.wire == 0x74F7);
    const auto enterListRequest = DecodeGuildTournamentEnterListDbGetRequest(ByteVector({0, 0, 0, 0}));
    CHECK(enterListRequest.ok());
    if (enterListRequest.ok()) CHECK(enterListRequest.value() == 0);
    CHECK(!DecodeGuildTournamentEnterListDbGetRequest(ByteVector({0, 0, 0})).ok());
    CHECK(EncodeGuildTournamentEnterListDbGetEmptySuccess() == ByteVector({
        0x50, 0x0D, 0x03, 0x00, 0x00}));
    const auto enterListEmptyFrame = EncodeFrame(Frame{
        kGuildTournamentEnterListDbGetAck.wire,
        EncodeGuildTournamentEnterListDbGetEmptySuccess()});
    CHECK(enterListEmptyFrame.ok());
    if (enterListEmptyFrame.ok()) {
        CHECK(enterListEmptyFrame.value() == ByteVector({
            0x07, 0xF7, 0x74, 0x50, 0x0D, 0x03, 0x00, 0x00}));
    }

    CHECK(kGuildAcademyStartDbAllRequest.wire == 0x9801);
    CHECK(kGuildAcademyStartDbAllAck.wire == 0x9802);
    const auto academyRequest = DecodeGuildAcademyStartDbAllRequest(ByteVector({0x30}));
    CHECK(academyRequest.ok());
    if (academyRequest.ok()) CHECK(academyRequest.value() == 0x30);
    CHECK(!DecodeGuildAcademyStartDbAllRequest(ByteVector({})).ok());
    CHECK(EncodeGuildAcademyStartDbAllEmptySuccess() == ByteVector({
        0x80, 0x17, 0x03, 0x00, 0x00}));
    const auto academyEmptyFrame = EncodeFrame(Frame{
        kGuildAcademyStartDbAllAck.wire,
        EncodeGuildAcademyStartDbAllEmptySuccess()});
    CHECK(academyEmptyFrame.ok());
    if (academyEmptyFrame.ok()) {
        CHECK(academyEmptyFrame.value() == ByteVector({
            0x07, 0x02, 0x98, 0x80, 0x17, 0x03, 0x00, 0x00}));
    }

    const S2SConnectionRequest request{
        .echoData = 0,
        .serverToId = 2,
        .serverFromId = 5,
        .serverFromWorldNum = 0,
        .serverFromZoneNum = 0,
    };

    const auto payload = EncodeS2SConnectionRequest(request);
    CHECK(payload == ByteVector({0x00, 0x02, 0x05, 0x00, 0x00, 0x07, 0x00}));

    const auto encodedRequest = EncodeFrame(Frame{kS2SConnectionRequest.wire, payload});
    CHECK(encodedRequest.ok());
    if (encodedRequest.ok()) {
        CHECK(encodedRequest.value() == ByteVector({0x09, 0x02, 0x08, 0x00, 0x02, 0x05, 0x00, 0x00, 0x07, 0x00}));
    }

    const auto readyPayload = EncodeS2SConnectionReady();
    CHECK(readyPayload.empty());
    const auto encodedReady = EncodeFrame(Frame{kS2SConnectionReady.wire, readyPayload});
    CHECK(encodedReady.ok());
    if (encodedReady.ok()) {
        CHECK(encodedReady.value() == ByteVector({0x02, 0x01, 0x08}));
    }

    const auto ackPayload = EncodeS2SConnectionAck(0);
    CHECK(ackPayload == ByteVector({0x00, 0x00, 0x00}));
    const auto encodedAck = EncodeFrame(Frame{kS2SConnectionAck.wire, ackPayload});
    CHECK(encodedAck.ok());
    if (encodedAck.ok()) {
        CHECK(encodedAck.value() == ByteVector({0x05, 0x03, 0x08, 0x00, 0x00, 0x00}));
    }

    const auto heartbeatRequest = EncodeFrame(Frame{kS2SHeartbeatRequest.wire, {}});
    CHECK(heartbeatRequest.ok());
    if (heartbeatRequest.ok()) {
        CHECK(heartbeatRequest.value() == ByteVector({0x02, 0x04, 0x08}));
    }

    const auto heartbeatAck = EncodeFrame(Frame{kS2SHeartbeatAck.wire, {}});
    CHECK(heartbeatAck.ok());
    if (heartbeatAck.ok()) {
        CHECK(heartbeatAck.value() == ByteVector({0x02, 0x05, 0x08}));
    }

    const auto decoded = DecodeS2SConnectionRequest(payload, 2);
    CHECK(decoded.ok());
    if (decoded.ok()) {
        CHECK(decoded.value().echoData == 0);
        CHECK(decoded.value().serverToId == 2);
        CHECK(decoded.value().serverFromId == 5);
        CHECK(decoded.value().serverFromWorldNum == 0);
        CHECK(decoded.value().serverFromZoneNum == 0);
        CHECK(decoded.value().key == 7);
    }

    auto shortPayload = payload;
    shortPayload.pop_back();
    CHECK(!DecodeS2SConnectionRequest(shortPayload, 2).ok());

    auto wrongTarget = payload;
    wrongTarget[1] = 3;
    wrongTarget[5] = 8;
    CHECK(!DecodeS2SConnectionRequest(wrongTarget, 2).ok());

    auto badKey = payload;
    badKey[5] = 6;
    CHECK(!DecodeS2SConnectionRequest(badKey, 2).ok());

    const AvatarListRequest avatarListRequest{
        .sessionHandle = 0,
        .accountId = 6,
    };
    const auto avatarListPayload = EncodeAvatarListRequest(avatarListRequest);
    CHECK(avatarListPayload == ByteVector({0x00, 0x00, 0x06, 0x00, 0x00, 0x00}));

    const auto avatarListFrame = EncodeFrame(Frame{kUserAvatarListRequest.wire, avatarListPayload});
    CHECK(avatarListFrame.ok());
    if (avatarListFrame.ok()) {
        CHECK(avatarListFrame.value() == ByteVector({
            0x08, 0x12, 0x0C, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00}));
    }

    const auto decodedAvatarList = DecodeAvatarListRequest(avatarListPayload);
    CHECK(decodedAvatarList.ok());
    if (decodedAvatarList.ok()) {
        CHECK(decodedAvatarList.value().sessionHandle == 0);
        CHECK(decodedAvatarList.value().accountId == 6);
    }
    CHECK(!DecodeAvatarListRequest(ByteVector({0x00, 0x00, 0x06})).ok());

    const auto emptyInfo = ValidateAvatarInfoResponse(ByteVector({0x34, 0x12, 0x00}));
    CHECK(emptyInfo.ok());
    if (emptyInfo.ok()) {
        CHECK(emptyInfo.value().sessionHandle == 0x1234);
        CHECK(emptyInfo.value().avatarCount == 0);
        CHECK(!emptyInfo.value().backendFailure);
    }

    const auto failurePayload = EncodeAvatarInfoFailure(0x1234);
    CHECK(failurePayload == ByteVector({0x34, 0x12, 0xFF}));
    const auto failedInfo = ValidateAvatarInfoResponse(failurePayload);
    CHECK(failedInfo.ok());
    if (failedInfo.ok()) {
        CHECK(failedInfo.value().sessionHandle == 0x1234);
        CHECK(failedInfo.value().avatarCount == 0xFF);
        CHECK(failedInfo.value().backendFailure);
    }

    ByteVector oneAvatar(3 + 125, 0);
    oneAvatar[0] = 0x34;
    oneAvatar[1] = 0x12;
    oneAvatar[2] = 1;
    const auto oneInfo = ValidateAvatarInfoResponse(oneAvatar);
    CHECK(oneInfo.ok());
    if (oneInfo.ok()) {
        CHECK(oneInfo.value().sessionHandle == 0x1234);
        CHECK(oneInfo.value().avatarCount == 1);
        CHECK(!oneInfo.value().backendFailure);
    }

    auto shortAvatarInfo = oneAvatar;
    shortAvatarInfo.pop_back();
    CHECK(!ValidateAvatarInfoResponse(shortAvatarInfo).ok());

    ByteVector tooMany(3 + 6 * 125, 0);
    tooMany[2] = 6;
    CHECK(!ValidateAvatarInfoResponse(tooMany).ok());

    return FinishTests("TW2012S2SPacketTests");
}
