#pragma once

#include "Protocol/TW2012/LoginPackets.h"

#include <cstdint>
#include <optional>
#include <string>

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
    virtual bool PrepareTransfer(
        std::uint8_t worldId,
        std::uint32_t accountId,
        ByteView guid) = 0;
};

}
