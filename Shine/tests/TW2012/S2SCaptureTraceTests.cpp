#include "Protocol/TW2012/S2SCaptureTrace.h"
#include "TestSupport.h"

#include <array>
#include <string>

using namespace Shine;
using namespace Shine::Protocol;
using namespace Shine::Protocol::TW2012;

int main() {
    const std::array<Byte, 4> chunk{0x01, 0x02, 0xA0, 0xFF};
    CHECK(FormatS2SRawChunkTrace("CHAR-S2S", 7, chunk) ==
          "CHAR-S2S conn=7 RX chunk bytes=4 raw=01-02-A0-FF");

    const Frame frame{0xBCD5, {0x03, 0x00, 0x0A, 0x00}};
    const std::array<Byte, 7> rawFrame{0x06, 0xD5, 0xBC, 0x03, 0x00, 0x0A, 0x00};
    CHECK(FormatS2SFrameTrace("CHAR-S2S", 12, frame, rawFrame) ==
          "CHAR-S2S conn=12 RX frame opcode=0xBCD5 payload=4 raw=06-D5-BC-03-00-0A-00 plaintext=03-00-0A-00");

    const Frame empty{0x0805, {}};
    const std::array<Byte, 3> rawEmpty{0x02, 0x05, 0x08};
    CHECK(FormatS2SFrameTrace("WMS-S2S", 3, empty, rawEmpty) ==
          "WMS-S2S conn=3 RX frame opcode=0x0805 payload=0 raw=02-05-08 plaintext=<empty>");

    return FinishTests("S2SCaptureTraceTests");
}
