#pragma once

#include "Common/Result.h"
#include "Protocol/Frame.h"

#include <cstdint>
#include <optional>

namespace Shine::TW2012::CharacterService {

struct RemoteIdentity {
    std::uint8_t serverId{};
    std::uint8_t worldId{};
    std::uint8_t zoneId{};
};

class S2SSession {
public:
    explicit S2SSession(std::uint8_t localServerId) noexcept;

    [[nodiscard]] Result<Protocol::Frame> OnAccepted();
    [[nodiscard]] Result<std::optional<Protocol::Frame>> OnFrame(const Protocol::Frame& frame);

    [[nodiscard]] bool authenticated() const noexcept { return remote_.has_value(); }
    [[nodiscard]] const std::optional<RemoteIdentity>& remoteIdentity() const noexcept { return remote_; }

private:
    std::uint8_t localServerId_{};
    bool readySent_{false};
    std::optional<RemoteIdentity> remote_{};
};

}
