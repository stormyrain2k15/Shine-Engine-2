#pragma once

#include "TW2012/Login/WorldTransferBroker.h"

#include <optional>
#include <string>

namespace Shine::TW2012::Tests {
class FakeWorldTransferBroker final : public Login::IWorldTransferBroker {
public:
    FakeWorldTransferBroker()
        : nextValidation{
            0x8F,0x08,0x81,0x7B,0x59,0x63,0x7C,0x7A,0x02,0x57,0xD0,0x71,0xB3,0x0D,0xD1,0x3C,
            0x17,0x10,0x95,0x79,0x98,0x43,0xCC,0x00,0x6B,0x2B,0x0A,0x29,0x23,0x0B,0xA8,0x19,
            0x9B,0x3E,0x69,0x51,0x7C,0x7A,0x80,0x67,0xAA,0x01,0xB9,0x01,0x59,0x7F,0xC0,0x10,
            0xA3,0x72,0xE7,0x2B,0xC5,0x3F,0xDA,0x6F,0x7F,0x5C,0x18,0x20,0x21,0x78,0x3F,0x57} {}

    std::optional<Login::WorldEndpoint> endpoint;
    bool prepareResult{true};
    int findCalls{};
    int prepareCalls{};
    int araPrepareCalls{};
    std::uint8_t lastWorldId{};
    std::uint16_t lastClientHandle{};
    std::uint32_t lastAccountId{};
    std::string lastUserId;
    std::string lastSpawnApps;
    ByteVector lastGuid;
    ByteVector nextValidation;

    std::optional<Login::WorldEndpoint> FindWorld(std::uint8_t worldId) override {
        ++findCalls;
        lastWorldId = worldId;
        if (!endpoint || endpoint->worldId != worldId) return std::nullopt;
        return endpoint;
    }

    std::optional<ByteVector> PrepareTransfer(
        std::uint8_t worldId,
        std::uint16_t clientHandle,
        std::uint32_t accountId,
        std::string_view userId) override {
        ++prepareCalls;
        lastWorldId = worldId;
        lastClientHandle = clientHandle;
        lastAccountId = accountId;
        lastUserId = std::string(userId);
        if (!prepareResult) return std::nullopt;
        lastGuid = nextValidation;
        return nextValidation;
    }

    std::optional<ByteVector> PrepareAraTransfer(
        std::uint8_t worldId,
        std::uint16_t clientHandle,
        std::uint32_t accountId,
        std::string_view userId,
        std::string_view spawnApps) override {
        ++araPrepareCalls;
        lastWorldId = worldId;
        lastClientHandle = clientHandle;
        lastAccountId = accountId;
        lastUserId = std::string(userId);
        lastSpawnApps = std::string(spawnApps);
        if (!prepareResult) return std::nullopt;
        lastGuid = nextValidation;
        return nextValidation;
    }
};
}
