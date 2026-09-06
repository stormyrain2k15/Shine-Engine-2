#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/S2SPackets.h"

#include <cstdint>

int main() {
    using namespace Shine;
    using namespace Shine::Protocol;
    using namespace Shine::Protocol::TW2012;

    CHECK(kGuildTournamentDbGetRequest.wire == 0x7485);
    CHECK(kGuildTournamentDbGetAck.wire == 0x7486);
    CHECK(kGuildTournamentDbGetAckPayloadSize == 204);

    const ByteVector requestPayload{0x4E, 0x4E, 0x45, 0x43};
    const auto request = DecodeGuildTournamentDbGetRequest(requestPayload);
    CHECK(request.ok());
    if (request.ok()) {
        CHECK(request.value() == 0x43454E4Eu);
    }
    CHECK(!DecodeGuildTournamentDbGetRequest(ByteVector({0x00, 0x00, 0x00})).ok());

    const auto empty = EncodeGuildTournamentDbGetEmptySuccess();
    CHECK(empty.size() == kGuildTournamentDbGetAckPayloadSize);
    if (empty.size() == kGuildTournamentDbGetAckPayloadSize) {
        CHECK(empty[0] == 0x40);
        CHECK(empty[1] == 0x0D);
        for (std::size_t i = 2; i < empty.size(); ++i) {
            CHECK(empty[i] == 0x00);
        }
    }

    const auto encoded = EncodeFrame(Frame{kGuildTournamentDbGetAck.wire, empty});
    CHECK(encoded.ok());
    if (encoded.ok()) {
        CHECK(encoded.value().size() == 207);
        CHECK(encoded.value()[0] == 0xCE);
        CHECK(encoded.value()[1] == 0x86);
        CHECK(encoded.value()[2] == 0x74);
        CHECK(encoded.value()[3] == 0x40);
        CHECK(encoded.value()[4] == 0x0D);
    }

    return FinishTests("TW2012GuildTournamentBootstrapTests");
}
