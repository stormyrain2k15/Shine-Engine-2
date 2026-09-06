#pragma once

#include "Common/Result.h"
#include "Protocol/TW2012/MidPackets.h"

#include <filesystem>
#include <string_view>
#include <vector>

namespace Shine::TW2012::Zone {

[[nodiscard]] Result<std::vector<Protocol::TW2012::MidMapInfo>> LoadMidMapCatalog(
    const std::filesystem::path& fieldPath,
    std::string_view nationColumn);

}
