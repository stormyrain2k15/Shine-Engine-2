#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <array>
#include <filesystem>

namespace Shine::TW2012::Zone {

[[nodiscard]] Result<std::array<Byte, Protocol::TW2012::kMapLoginAckParameterSize>>
BuildMapLoginParameterData(
    const std::filesystem::path& worldDataRoot,
    const Protocol::TW2012::CharacterBaseData& base,
    const Protocol::TW2012::CharacterShapeData& shape);

}
