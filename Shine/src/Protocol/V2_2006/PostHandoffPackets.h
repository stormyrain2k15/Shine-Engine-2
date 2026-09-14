#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"

#include <cstdint>
#include <utility>

namespace Shine::Protocol::V2_2006 {

[[nodiscard]] inline Result<Protocol::Frame> BuildPostHandoffCompletionResponse(
    std::uint16_t requestOpcode,
    ByteView requestPayload) {
    if (!requestPayload.empty()) {
        return Result<Protocol::Frame>::Failure(
            "Shine V2 2006 post-handoff completion request must have empty payload");
    }

    std::uint16_t responseOpcode = 0;
    switch (requestOpcode) {
    case 0x7002:
        responseOpcode = 0x7003;
        break;
    case 0x700E:
        responseOpcode = 0x700F;
        break;
    case 0x700A:
        responseOpcode = 0x700B;
        break;
    default:
        return Result<Protocol::Frame>::Failure(
            "opcode is not a Shine V2 2006 post-handoff completion request");
    }

    return Result<Protocol::Frame>::Success(
        Protocol::Frame{responseOpcode, ByteVector{0x00}});
}

}
