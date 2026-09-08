#pragma once

#include "Net/TcpConnection.h"
#include "Net/TcpServer.h"
#include "TW2012/Data/NpcCommerceCatalog.h"
#include "TW2012/Data/WorldSpawnCatalog.h"
#include "TW2012/Data/ZoneOwnershipCatalog.h"
#include "TW2012/Zone/Config.h"
#include "TW2012/Zone/WorldManagerBootstrapClient.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace Shine::TW2012::Zone {

class Server {
public:
    explicit Server(const Config& config);

    void Run();

private:
    static std::uint16_t MakeXorPosition();
    std::uint16_t NextPlayerHandle();
    void ServePlayer(std::unique_ptr<Net::TcpConnection> connection);
    void Log(const std::string& message);

    Config config_;
    std::unique_ptr<WorldManagerBootstrapClient> worldManagerBootstrap_;
    std::unique_ptr<Data::WorldSpawnCatalog> worldSpawns_;
    std::unique_ptr<Data::ZoneOwnershipCatalog> zoneOwnership_;
    std::unique_ptr<Data::NpcCommerceCatalog> npcCommerce_;
    Net::TcpServer playerServer_;
    std::atomic<std::uint32_t> nextPlayerHandle_{1};
    std::mutex logMutex_;
};

}
