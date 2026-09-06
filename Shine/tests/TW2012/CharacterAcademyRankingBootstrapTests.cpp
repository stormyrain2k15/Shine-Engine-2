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

    return FinishTests("TW2012CharacterAcademyRankingBootstrapTests");
}
