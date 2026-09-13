#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <filesystem>

[[nodiscard]] Shine::Result<Shine::ByteVector> BuildTw2012ShnChecksumBlock(
    const std::filesystem::path& dataRoot);
