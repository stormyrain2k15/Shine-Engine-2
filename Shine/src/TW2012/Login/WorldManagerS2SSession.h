#pragma once

#include "Common/Result.h"
#include "Protocol/Frame.h"

#include <cstdint>
#include <optional>

namespace Shine::TW2012::Login {

class WorldManagerS2SSession {
public:
    struct RemoteIdentity {
        std::uint8_t serverId{};
        std::uint8_t worldId{};
        std::uint8_t zoneId{};
    };

    [[nodiscard]] Result<Protocol::Frame> OnAccepted();
    [[nodiscard]] Result<std::optional<Protocol::Frame>> OnFrame(const Protocol::Frame& frame);

    [[nodiscard]] bool authenticated() const noexcept { return remote_.has_value(); }
    [[nodiscard]] const std::optional<RemoteIdentity>& remoteIdentity() const noexcept { return remote_; }

private:
    static constexpr std::uint8_t kLoginServerId = 1;
    static constexpr std::uint8_t kWorldManagerServerId = 5;

    bool readySent_{};
    std::optional<RemoteIdentity> remote_;
};

}
