#pragma once

#include "Net/TcpServer.h"
#include "TW2012/WorldManager/CharacterServiceClient.h"
#include "TW2012/WorldManager/Config.h"
#include "TW2012/WorldManager/LoginControlClient.h"
#include "TW2012/WorldManager/TransferRegistry.h"
#include "TW2012/WorldManager/ZoneTransferRegistry.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace Shine::TW2012::WorldManager {

class Server {
public:
    Server(
        const Config& config,
        CharacterServiceClient& characterService);
    void Run();

private:
    static std::uint16_t MakeXorPosition();
    std::uint16_t AllocateWorldManagerHandle();
    void ServePlayer(
        std::uint16_t worldManagerHandle,
        std::unique_ptr<Net::TcpConnection> connection);
    void ServeZoneService(std::uint64_t connectionId, std::unique_ptr<Net::TcpConnection> connection);
    void RunZoneService();
    void Log(const std::string& message);

    Config config_;
    CharacterServiceClient& characterService_;
    TransferRegistry transfers_;
    ZoneTransferRegistry zoneTransfers_;
    LoginControlClient loginControl_;
    Net::TcpServer playerServer_;
    Net::TcpServer zoneServiceServer_;
    std::atomic<std::uint32_t> nextWorldManagerHandle_{1};
    std::atomic<std::uint64_t> nextZoneConnectionId_{1};
    std::mutex logMutex_;
};

}
