#pragma once

#include "Common/Result.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Shine::TW2012::Data {

struct ZoneOwnedMap {
    std::string mapIdClient;
    std::string subFrom;
    std::string subTo;
    std::uint8_t serial{};
    std::size_t sourceOrder{};
};

class ZoneOwnershipCatalog {
public:
    [[nodiscard]] static Result<ZoneOwnershipCatalog> Load(
        const std::filesystem::path& fieldPath,
        std::string_view nationColumn,
        std::uint16_t zoneId);

    [[nodiscard]] static Result<ZoneOwnershipCatalog> ParseForTesting(
        std::string_view fieldText,
        std::string_view nationColumn,
        std::uint16_t zoneId);

    [[nodiscard]] static ZoneOwnershipCatalog FromMaps(std::vector<ZoneOwnedMap> maps);

    [[nodiscard]] std::span<const ZoneOwnedMap> maps() const noexcept { return maps_; }
    [[nodiscard]] bool owns(std::string_view mapName) const noexcept;
    [[nodiscard]] const ZoneOwnedMap* find(std::string_view mapName) const noexcept;
    [[nodiscard]] std::vector<std::string> expandedMapNames() const;

private:
    std::vector<ZoneOwnedMap> maps_;
};

}
