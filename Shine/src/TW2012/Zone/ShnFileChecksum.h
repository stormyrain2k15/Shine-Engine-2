#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace Shine::TW2012::Zone {

inline constexpr std::size_t kCheckedShnFileCount = 30;
inline constexpr std::size_t kShnChecksumHexSize = 32;
inline constexpr std::size_t kShnChecksumBlockSize = kCheckedShnFileCount * kShnChecksumHexSize;

struct ShnChecksumMismatch {
    std::size_t index{};
    std::string fileName;
    std::string expectedClientHash;
    std::string serverHash;
};

struct ShnChecksumValidation {
    std::optional<ShnChecksumMismatch> mismatch;
};

[[nodiscard]] const std::array<std::string_view, kCheckedShnFileCount>& CheckedShnFileNames();
[[nodiscard]] Result<std::string> ComputeShnFileChecksum(ByteView encryptedFile);
[[nodiscard]] Result<std::string> ComputeShnFileChecksum(const std::filesystem::path& path);
[[nodiscard]] Result<ShnChecksumValidation> ValidateShnFileChecksums(
    const std::filesystem::path& root,
    ByteView clientChecksumBlock);

}
