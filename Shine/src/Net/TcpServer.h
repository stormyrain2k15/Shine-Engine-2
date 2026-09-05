#pragma once

#include "Common/Result.h"
#include "Net/TcpConnection.h"

#include <winsock2.h>

#include <cstdint>
#include <memory>
#include <string>

namespace Shine::Net {

class TcpServer {
public:
    TcpServer(std::string bindAddress, std::uint16_t port);
    ~TcpServer();

    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    [[nodiscard]] Result<std::unique_ptr<TcpConnection>> Accept();

private:
    SOCKET listener_{INVALID_SOCKET};
};

}
