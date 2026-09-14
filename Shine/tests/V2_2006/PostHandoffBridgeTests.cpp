#include "TestSupport.h"
#include "TW2012/WorldManager/CharacterLoginBridge.h"

using namespace Shine;
using namespace Shine::TW2012::WorldManager;

int main() {
    const auto reply7002 = BuildRetailPostHandoffResponse(0x7002, ByteView{});
    CHECK(reply7002.ok());
    CHECK(reply7002.ok() && reply7002.value().has_value());
    if (reply7002.ok() && reply7002.value()) {
        CHECK(reply7002.value()->opcode == 0x7003);
        CHECK(reply7002.value()->payload == ByteVector({0x00}));
    }

    const auto reply700E = BuildRetailPostHandoffResponse(0x700E, ByteView{});
    CHECK(reply700E.ok());
    CHECK(reply700E.ok() && reply700E.value().has_value());
    if (reply700E.ok() && reply700E.value()) {
        CHECK(reply700E.value()->opcode == 0x700F);
        CHECK(reply700E.value()->payload == ByteVector({0x00}));
    }

    const auto reply700A = BuildRetailPostHandoffResponse(0x700A, ByteView{});
    CHECK(reply700A.ok());
    CHECK(reply700A.ok() && reply700A.value().has_value());
    if (reply700A.ok() && reply700A.value()) {
        CHECK(reply700A.value()->opcode == 0x700B);
        CHECK(reply700A.value()->payload == ByteVector({0x00}));
    }

    return FinishTests("V2_2006_PostHandoffBridgeTests");
}
