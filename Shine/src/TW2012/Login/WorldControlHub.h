#pragma once

#include "Net/TcpServer.h"
#include "TW2012/Login/WorldDirectory.h"
#include "TW2012/Login/WorldTransferBroker.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

namespace Shine::TW2012::Login {

class WorldControlHub final : public IWorldTransferBroker {
public:
    using DiagnosticSink = std::function<void(const std::string&)>;
    using NativeTransferSink = std::function<std::optional<ByteVector>(
        std::uint8_t,
        std::uint16_t,
        std::uint32_t,
        std::string_view)>;
    using AraNativeTransferSink = std::function<std::optional<ByteVector>(
        std::uint8_t,
        std::uint16_t,
        std::uint32_t,
        std::string_view,
        std::string_view)>;

    WorldControlHub(std::string bindAddress,
                    std::uint16_t port,
                    WorldDirectory& worlds,
                    NativeTransferSink nativeTransfer,
                    DiagnosticSink diagnostics = {});

    WorldControlHub(std::string bindAddress,
                    std::uint16_t port,
                    WorldDirectory& worlds,
                    NativeTransferSink nativeTransfer,
                    AraNativeTransferSink araNativeTransfer,
                    DiagnosticSink diagnostics = {});

    void Run();

    [[nodiscard]] std::optional<WorldEndpoint> FindWorld(std::uint8_t worldId) override;
    [[nodiscard]] std::optional<ByteVector> PrepareTransfer(
        std::uint8_t worldId,
        std::uint16_t clientHandle,
        std::uint32_t userNo,
        std::string_view userId) override;
    [[nodiscard]] std::optional<ByteVector> PrepareAraTransfer(
        std::uint8_t worldId,
        std::uint16_t clientHandle,
        std::uint32_t userNo,
        std::string_view userId,
        std::string_view spawnApps) override;

private:
    struct Channel {
        WorldEndpoint endpoint;
        std::shared_ptr<Net::TcpConnection> connection;
    };

    void Serve(std::shared_ptr<Net::TcpConnection> connection);
    bool HandleLine(const std::string& line,
                    const std::shared_ptr<Net::TcpConnection>& connection,
                    std::shared_ptr<Channel>& registered);
    bool IsConfiguredWorld(std::uint8_t worldId) const;
    void Log(const std::string& message) const;

    Net::TcpServer server_;
    WorldDirectory& worlds_;
    NativeTransferSink nativeTransfer_;
    AraNativeTransferSink araNativeTransfer_;
    DiagnosticSink diagnostics_;
    std::mutex mutex_;
    std::map<std::uint8_t, std::shared_ptr<Channel>> channels_;
};

}
