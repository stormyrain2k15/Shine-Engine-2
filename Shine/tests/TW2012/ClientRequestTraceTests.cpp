#include "TestSupport.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/ClientRequestTrace.h"

int main() {
    using namespace Shine;
    using namespace Shine::Protocol;
    using namespace Shine::Protocol::TW2012;

    const ByteVector raw{0x54, 0xF8, 0xB3};
    CHECK(FormatClientRawTrace(raw) ==
          "CLIENT RX raw bytes=3 raw=54-F8-B3");

    Frame request{0x0C1B, ByteVector{0xDE, 0xAD}};
    const auto opcodeBefore = request.opcode;
    const auto payloadBefore = request.payload;

    CHECK(FormatClientRequestTrace(request) ==
          "CLIENT REQ opcode=0x0C1B payload=2");
    CHECK(FormatClientPayloadTrace(request, false) ==
          "CLIENT REQ plaintext=DE-AD");
    CHECK(FormatClientPayloadTrace(request, true) ==
          "CLIENT REQ plaintext=<redacted>");

    CHECK(request.opcode == opcodeBefore);
    CHECK(request.payload == payloadBefore);

    const Frame empty{0x7FFF, {}};
    CHECK(FormatClientRequestTrace(empty) ==
          "CLIENT REQ opcode=0x7FFF payload=0");
    CHECK(FormatClientPayloadTrace(empty, false) ==
          "CLIENT REQ plaintext=<empty>");

    return FinishTests("TW2012ClientRequestTraceTests");
}
