#pragma once

#include "Common/Bytes.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/NpcScheduleReactionOpcodes.h"

#include <cstdint>

namespace Shine::Protocol::TW2012 {

struct NpcActionCommand {
    std::uint8_t type{};
    std::uint16_t npcHandle{};
    std::uint32_t eCode{};
};

[[nodiscard]] ByteVector EncodeNpcActionCommand(const NpcActionCommand& command);
[[nodiscard]] Frame BuildNpcActionFrame(const NpcActionCommand& command);

}
