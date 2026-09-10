#include "Protocol/TW2012/EventNpcPackets.h"

#include "Common/Bytes.h"

#include <utility>

namespace Shine::Protocol::TW2012 {

Result<Frame> BuildEventNpcFrame(Opcode opcode, std::string_view mobIndex) {
    if (mobIndex.size() > 32U) {
        return Result<Frame>::Failure("event NPC Mob_Inx exceeds native 32-byte Name8 width");
    }
    if (opcode != kEventNpcStandStartZone.wire &&
        opcode != kEventNpcStandEndZone.wire &&
        opcode != kEventNpcStandStartClient.wire &&
        opcode != kEventNpcStandEndClient.wire) {
        return Result<Frame>::Failure("opcode is not an event NPC stand packet");
    }

    ByteVector payload(32U, 0U);
    for (std::size_t i = 0; i < mobIndex.size(); ++i) {
        payload[i] = static_cast<Byte>(mobIndex[i]);
    }
    return Result<Frame>::Success(Frame{opcode, std::move(payload)});
}

}
