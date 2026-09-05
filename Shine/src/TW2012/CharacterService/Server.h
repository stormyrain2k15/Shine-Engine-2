#pragma once

#include "Net/TcpServer.h"
#include "TW2012/CharacterService/AvatarCreateHandler.h"
#include "TW2012/CharacterService/AvatarListHandler.h"
#include "TW2012/CharacterService/CharacterRepository.h"
#include "TW2012/CharacterService/Config.h"

#include <memory>

namespace Shine::TW2012::CharacterService {

class Server {
public:
    Server(Config config, ICharacterRepository& characters);

    void Run();

private:
    void ServeConnection(std::unique_ptr<Net::TcpConnection> connection);
    static void Log(const std::string& message);

    Config config_;
    AvatarListHandler avatarList_;
    AvatarCreateHandler avatarCreate_;
    Net::TcpServer server_;
};

}
