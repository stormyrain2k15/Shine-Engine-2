#pragma once

#include "Net/TcpServer.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace Shine::TW2012::Login {

class WorldManagerS2SHub {
public:
    using DiagnosticSink = std::function<void(const std::string&)>;

    WorldManagerS2SHub(std::string bindAddress,
                       std::uint16_t port,
                       DiagnosticSink diagnostics = {});

    void Run();

private:
    void ServeConnection(std::uint64_t connectionId,
                         std::unique_ptr<Net::TcpConnection> connection);
    void Log(const std::string& message) const;

    std::string bindAddress_;
    std::uint16_t port_{};
    Net::TcpServer server_;
    DiagnosticSink diagnostics_;
    std::atomic<std::uint64_t> nextConnectionId_{1};
};

}
