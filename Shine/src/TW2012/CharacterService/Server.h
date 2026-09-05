#pragma once

#include "Net/TcpServer.h"
#include "TW2012/CharacterService/AvatarCreateHandler.h"
#include "TW2012/CharacterService/AvatarListHandler.h"
#include "TW2012/CharacterService/CharacterRepository.h"
#include "TW2012/CharacterService/Config.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>

namespace Shine::TW2012::CharacterService {

class Server {
public:
    Server(Config config, ICharacterRepository& characters);

    void Run();

private:
    void ServeConnection(std::uint64_t connectionId, std::unique_ptr<Net::TcpConnection> connection);
    void Log(const std::string& message);

    Config config_;
    ICharacterRepository& characters_;
    AvatarListHandler avatarList_;
    AvatarCreateHandler avatarCreate_;
    Net::TcpServer server_;
    std::atomic<std::uint64_t> nextConnectionId_{1};
    std::mutex logMutex_;
};

}
