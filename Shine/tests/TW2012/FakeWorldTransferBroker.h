#pragma once

#include "TW2012/Login/WorldTransferBroker.h"

#include <optional>

namespace Shine::TW2012::Tests {
class FakeWorldTransferBroker final : public Login::IWorldTransferBroker {
public:
    std::optional<Login::WorldEndpoint> endpoint;
    bool prepareResult{true};
    int findCalls{};
    int prepareCalls{};
    std::uint8_t lastWorldId{};
    std::uint32_t lastAccountId{};
    ByteVector lastGuid;

    std::optional<Login::WorldEndpoint> FindWorld(std::uint8_t worldId) override {
        ++findCalls;
        lastWorldId = worldId;
        if (!endpoint || endpoint->worldId != worldId) return std::nullopt;
        return endpoint;
    }

    bool PrepareTransfer(
        std::uint8_t worldId,
        std::uint32_t accountId,
        ByteView guid) override {
        ++prepareCalls;
        lastWorldId = worldId;
        lastAccountId = accountId;
        lastGuid.assign(guid.begin(), guid.end());
        return prepareResult;
    }
};
}
