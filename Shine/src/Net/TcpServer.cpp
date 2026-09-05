#include "Net/TcpServer.h"

#include <ws2tcpip.h>

#include <stdexcept>
#include <string>

namespace Shine::Net {

TcpServer::TcpServer(std::string bindAddress, std::uint16_t port) {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;

    addrinfo* addresses = nullptr;
    const std::string service = std::to_string(port);
    const int lookup = getaddrinfo(bindAddress.c_str(), service.c_str(), &hints, &addresses);
    if (lookup != 0) {
        throw std::runtime_error("getaddrinfo failed: " + std::to_string(lookup));
    }

    int lastError = 0;
    for (auto* address = addresses; address != nullptr; address = address->ai_next) {
        SOCKET candidate = ::socket(
            address->ai_family, address->ai_socktype, address->ai_protocol);
        if (candidate == INVALID_SOCKET) {
            lastError = WSAGetLastError();
            continue;
        }

        BOOL reuse = TRUE;
        ::setsockopt(candidate, SOL_SOCKET, SO_REUSEADDR,
                     reinterpret_cast<const char*>(&reuse), sizeof(reuse));

        if (::bind(candidate, address->ai_addr,
                   static_cast<int>(address->ai_addrlen)) == SOCKET_ERROR) {
            lastError = WSAGetLastError();
            ::closesocket(candidate);
            continue;
        }
        if (::listen(candidate, SOMAXCONN) == SOCKET_ERROR) {
            lastError = WSAGetLastError();
            ::closesocket(candidate);
            continue;
        }

        listener_ = candidate;
        break;
    }

    freeaddrinfo(addresses);
    if (listener_ == INVALID_SOCKET) {
        throw std::runtime_error("failed to bind/listen: " + std::to_string(lastError));
    }
}

TcpServer::~TcpServer() {
    if (listener_ != INVALID_SOCKET) {
        ::closesocket(listener_);
        listener_ = INVALID_SOCKET;
    }
}

Result<std::unique_ptr<TcpConnection>> TcpServer::Accept() {
    SOCKET socket = ::accept(listener_, nullptr, nullptr);
    if (socket == INVALID_SOCKET) {
        return Result<std::unique_ptr<TcpConnection>>::Failure(
            "accept failed: " + std::to_string(WSAGetLastError()));
    }
    return Result<std::unique_ptr<TcpConnection>>::Success(
        std::make_unique<TcpConnection>(socket));
}

}
