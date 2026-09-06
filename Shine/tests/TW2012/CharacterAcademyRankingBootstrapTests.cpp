#include "TestSupport.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/CharacterService/S2SSession.h"

int main() {
    using namespace Shine;
    using namespace Shine::Protocol;
    using namespace Shine::Protocol::TW2012;
    using namespace Shine::TW2012::CharacterService;

    S2SSession session(2);
    CHECK(session.OnAccepted().ok());

    const S2SConnectionRequest wmRequest{
        .echoData = 0,
        .serverToId = 2,
        .serverFromId = 5,
        .serverFromWorldNum = 0,
        .serverFromZoneNum = 0,
    };
    CHECK(session.OnFrame(Frame{
        kS2SConnectionRequest.wire,
        EncodeS2SConnectionRequest(wmRequest)}).ok());
    CHECK(session.authenticated());

    const auto ranking = session.OnFrame(Frame{
        0x9803,
        ByteVector{0x01, 0x00, 0x00, 0x00}});
    CHECK(ranking.ok());
    if (ranking.ok()) {
        CHECK(ranking.value().has_value());
        if (ranking.value().has_value()) {
            CHECK(ranking.value()->opcode == 0x9804);
            CHECK(ranking.value()->payload == ByteVector({
                0xB8, 0x18, 0x03,
                0x00, 0x00, 0x00, 0x00,
                0x00, 0x00, 0x00, 0x00}));
        }
    }

    const auto auctionExpiration = session.OnFrame(Frame{
        0xB802,
        ByteVector{0xF0, 0x00}});
    CHECK(auctionExpiration.ok());
    if (auctionExpiration.ok()) {
        CHECK(auctionExpiration.value().has_value());
        if (auctionExpiration.value().has_value()) {
            CHECK(auctionExpiration.value()->opcode == 0xB803);
            CHECK(auctionExpiration.value()->payload == ByteVector({0x00, 0x00}));
        }
    }

    const auto tournamentMatchTime = session.OnFrame(Frame{
        0x7499,
        ByteVector{
            0x6A, 0x4C, 0xA0, 0xFB, 0x9E, 0x6A,
            0xA0, 0xFB, 0x9E, 0x6A, 0xD0, 0x8A, 0xA3, 0x6A,
            0x70, 0xD9, 0xA5, 0x6A, 0x80, 0xE7, 0xA5, 0x6A,
            0x90, 0xF5, 0xA5, 0x6A, 0xA0, 0x03, 0xA6, 0x6A,
            0x10, 0x47, 0xA7, 0x6A, 0x20, 0x55, 0xA7, 0x6A,
            0xA8, 0x35, 0xA8, 0x6A}});
    CHECK(tournamentMatchTime.ok());
    if (tournamentMatchTime.ok()) {
        CHECK(tournamentMatchTime.value().has_value());
        if (tournamentMatchTime.value().has_value()) {
            CHECK(tournamentMatchTime.value()->opcode == 0x749A);
            CHECK(tournamentMatchTime.value()->payload == ByteVector({
                0x40, 0x0D, 0xA0, 0xFB, 0x9E, 0x6A}));
        }
    }

    const auto midInitCompleteCount = session.OnFrame(Frame{
        0xC00C,
        ByteVector{0x00}});
    CHECK(midInitCompleteCount.ok());
    if (midInitCompleteCount.ok()) {
        CHECK(!midInitCompleteCount.value().has_value());
    }

    return FinishTests("TW2012CharacterAcademyRankingBootstrapTests");
}
