#pragma once

#include "Net/TcpServer.h"
#include "TW2012/GameLogService/Config.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace Shine::TW2012::GameLogService {

class Server {
public:
    explicit Server(Config config);

    void Run();

private:
    void ServeConnection(std::uint64_t connectionId, std::unique_ptr<Net::TcpConnection> connection);
    void Log(const std::string& message);

    Config config_;
    Net::TcpServer server_;
    std::atomic<std::uint64_t> nextConnectionId_{1};
    std::mutex logMutex_;
};

}
