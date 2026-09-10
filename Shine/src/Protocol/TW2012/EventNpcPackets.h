#pragma once

#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/NpcScheduleReactionOpcodes.h"

#include <string_view>

namespace Shine::Protocol::TW2012 {

[[nodiscard]] Result<Frame> BuildEventNpcFrame(Opcode opcode, std::string_view mobIndex);

}
