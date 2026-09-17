#pragma once

#include "Protocol/TW2012/LoginPackets.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Shine::TW2012::Login {

struct WorldEndpoint {
    std::uint8_t worldId{};
    Protocol::TW2012::WorldStatus status{Protocol::TW2012::WorldStatus::Offline};
    std::string host;
    std::uint16_t playerPort{};
};

class IWorldTransferBroker {
public:
    virtual ~IWorldTransferBroker() = default;

    [[nodiscard]] virtual std::optional<WorldEndpoint> FindWorld(std::uint8_t worldId) = 0;
    [[nodiscard]] virtual std::optional<ByteVector> PrepareTransfer(
        std::uint8_t worldId,
        std::uint16_t clientHandle,
        std::uint32_t userNo,
        std::string_view userId) = 0;

    [[nodiscard]] virtual std::optional<ByteVector> PrepareAraTransfer(
        std::uint8_t,
        std::uint16_t,
        std::uint32_t,
        std::string_view,
        std::string_view) {
        return std::nullopt;
    }
};

}
