#include "Net/TcpClient.h"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <string>

namespace Shine::Net {

Result<std::unique_ptr<TcpConnection>> ConnectTcp(
    const std::string& host,
    std::uint16_t port) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    addrinfo* results = nullptr;
    const std::string service = std::to_string(port);
    const int resolved = getaddrinfo(host.c_str(), service.c_str(), &hints, &results);
    if (resolved != 0) {
        return Result<std::unique_ptr<TcpConnection>>::Failure(
            "getaddrinfo failed for " + host + ':' + service + " error=" +
            std::to_string(resolved));
    }

    SOCKET connected = INVALID_SOCKET;
    int lastError = 0;
    for (auto* address = results; address != nullptr; address = address->ai_next) {
        SOCKET socketHandle = socket(
            address->ai_family, address->ai_socktype, address->ai_protocol);
        if (socketHandle == INVALID_SOCKET) {
            lastError = WSAGetLastError();
            continue;
        }
        if (connect(socketHandle, address->ai_addr,
                    static_cast<int>(address->ai_addrlen)) == 0) {
            connected = socketHandle;
            break;
        }
        lastError = WSAGetLastError();
        closesocket(socketHandle);
    }
    freeaddrinfo(results);

    if (connected == INVALID_SOCKET) {
        return Result<std::unique_ptr<TcpConnection>>::Failure(
            "connect failed for " + host + ':' + service + " error=" +
            std::to_string(lastError));
    }

    return Result<std::unique_ptr<TcpConnection>>::Success(
        std::make_unique<TcpConnection>(connected));
}

}
