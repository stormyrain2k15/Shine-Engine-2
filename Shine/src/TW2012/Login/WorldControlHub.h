#pragma once

#include "Net/TcpServer.h"
#include "TW2012/Login/WorldDirectory.h"
#include "TW2012/Login/WorldTransferBroker.h"

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>

namespace Shine::TW2012::Login {

class WorldControlHub final : public IWorldTransferBroker {
public:
    using DiagnosticSink = std::function<void(const std::string&)>;

    WorldControlHub(std::string bindAddress,
                    std::uint16_t port,
                    WorldDirectory& worlds,
                    DiagnosticSink diagnostics = {});

    void Run();

    [[nodiscard]] std::optional<WorldEndpoint> FindWorld(std::uint8_t worldId) override;
    bool PrepareTransfer(std::uint8_t worldId,
                         std::uint32_t accountId,
                         ByteView guid) override;

private:
    struct Channel {
        WorldEndpoint endpoint;
        std::shared_ptr<Net::TcpConnection> connection;
        std::mutex sendMutex;
        std::mutex readyMutex;
        std::condition_variable readyCv;
        std::set<std::string> readyGuids;
    };

    void Serve(std::shared_ptr<Net::TcpConnection> connection);
    bool HandleLine(const std::string& line,
                    const std::shared_ptr<Net::TcpConnection>& connection,
                    std::shared_ptr<Channel>& registered);
    bool IsConfiguredWorld(std::uint8_t worldId) const;
    void Log(const std::string& message) const;

    Net::TcpServer server_;
    WorldDirectory& worlds_;
    DiagnosticSink diagnostics_;
    std::mutex mutex_;
    std::map<std::uint8_t, std::shared_ptr<Channel>> channels_;
};

}
