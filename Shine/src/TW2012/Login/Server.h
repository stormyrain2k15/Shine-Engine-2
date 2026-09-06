#pragma once

#include "Net/TcpServer.h"
#include "TW2012/Login/AccountRepository.h"
#include "TW2012/Login/Config.h"
#include "TW2012/Login/WorldControlHub.h"
#include "TW2012/Login/WorldDirectory.h"
#include "TW2012/Login/WorldManagerS2SHub.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace Shine::TW2012::Login {
class Server {
public:
    Server(const Config& config, IAccountRepository& accounts);
    void Run();

private:
    static WorldDirectory BuildWorldDirectory(const Config& config);
    static std::uint16_t MakeXorPosition();
    void Serve(std::unique_ptr<Net::TcpConnection> connection);
    void Log(const std::string& message);

    IAccountRepository& accounts_;
    WorldDirectory worlds_;
    WorldManagerS2SHub worldS2S_;
    WorldControlHub worldControl_;
    Net::TcpServer server_;
    std::mutex logMutex_;
};
}
