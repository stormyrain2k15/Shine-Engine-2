#pragma once

#include "Net/TcpServer.h"
#include "Protocol/Ara2016/WorldHandoffPackets.h"
#include "Protocol/TW2012/LoginPackets.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace Shine::TW2012::Login {

class WorldManagerS2SHub {
public:
    using DiagnosticSink = std::function<void(const std::string&)>;
    using PopulationSink = std::function<void(std::uint8_t, std::uint16_t, std::uint16_t)>;

    WorldManagerS2SHub(std::string bindAddress,
                       std::uint16_t port,
                       DiagnosticSink diagnostics = {},
                       PopulationSink populationSink = {});

    void Run();
    [[nodiscard]] std::optional<ByteVector> PrepareTransfer(
        std::uint8_t worldId,
        std::uint16_t clientHandle,
        std::uint32_t userNo,
        std::string_view userId);
    [[nodiscard]] std::optional<ByteVector> PrepareAraTransfer(
        std::uint8_t worldId,
        std::uint16_t clientHandle,
        std::uint32_t userNo,
        std::string_view userId,
        std::string_view spawnApps);

private:
    struct Channel {
        std::uint8_t worldId{};
        std::shared_ptr<Net::TcpConnection> connection;
        std::mutex sendMutex;
        std::mutex ackMutex;
        std::condition_variable ackCv;
        std::map<std::uint32_t, Protocol::TW2012::WillLoginAck> acks;
        std::map<std::uint32_t, ByteVector> araAcks;
        std::map<std::uint16_t, Protocol::Ara2016::WillLoginRequest> araPending;
        std::atomic<bool> active{false};
    };

    void ServeConnection(std::uint64_t connectionId,
                         std::shared_ptr<Net::TcpConnection> connection);
    void RegisterChannel(const std::shared_ptr<Channel>& channel);
    void UnregisterChannel(const std::shared_ptr<Channel>& channel);
    std::uint16_t AllocateTransferSlot(std::uint8_t worldId);
    std::array<Byte, Protocol::TW2012::kWillLoginValidationWidth> MakeValidation(
        std::uint16_t slot);
    void Log(const std::string& message) const;

    std::string bindAddress_;
    std::uint16_t port_{};
    Net::TcpServer server_;
    DiagnosticSink diagnostics_;
    PopulationSink populationSink_;
    std::atomic<std::uint64_t> nextConnectionId_{1};

    std::mutex channelsMutex_;
    std::map<std::uint8_t, std::shared_ptr<Channel>> channels_;
    std::map<std::uint8_t, std::uint16_t> transferCounters_;
    std::mutex randMutex_;
    std::uint32_t randState_{};
};

}
