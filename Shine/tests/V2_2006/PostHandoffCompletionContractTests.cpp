#include "TestSupport.h"
#include "Protocol/V2_2006/PostHandoffPackets.h"

using namespace Shine;
using namespace Shine::Protocol::V2_2006;

int main() {
    const auto optionData = BuildPostHandoffCompletionResponse(0x7002, ByteView{});
    CHECK(optionData.ok());
    if (optionData.ok()) {
        CHECK(optionData.value().opcode == 0x7003);
        CHECK(optionData.value().payload == ByteVector({0x00}));
    }

    const auto auxiliaryData = BuildPostHandoffCompletionResponse(0x700E, ByteView{});
    CHECK(auxiliaryData.ok());
    if (auxiliaryData.ok()) {
        CHECK(auxiliaryData.value().opcode == 0x700F);
        CHECK(auxiliaryData.value().payload == ByteVector({0x00}));
    }

    const auto optionTail = BuildPostHandoffCompletionResponse(0x700A, ByteView{});
    CHECK(optionTail.ok());
    if (optionTail.ok()) {
        CHECK(optionTail.value().opcode == 0x700B);
        CHECK(optionTail.value().payload == ByteVector({0x00}));
    }

    CHECK(!BuildPostHandoffCompletionResponse(0x7002, ByteVector{0x01}).ok());
    CHECK(!BuildPostHandoffCompletionResponse(0x700E, ByteVector{0x01}).ok());
    CHECK(!BuildPostHandoffCompletionResponse(0x700A, ByteVector{0x01}).ok());
    CHECK(!BuildPostHandoffCompletionResponse(0x7004, ByteView{}).ok());

    return FinishTests("V2_2006_PostHandoffCompletionContractTests");
}
