#include "Net/TcpConnection.h"

#include <algorithm>
#include <climits>
#include <string>

namespace Shine::Net {

TcpConnection::TcpConnection(SOCKET socket) noexcept : socket_(socket) {}

TcpConnection::~TcpConnection() {
    Close();
}

void TcpConnection::Send(ByteView bytes) {
    std::size_t offset = 0;
    while (offset < bytes.size() && IsOpen()) {
        const auto remaining = bytes.size() - offset;
        const int chunk = static_cast<int>(std::min<std::size_t>(remaining, INT_MAX));
        const int sent = ::send(
            socket_, reinterpret_cast<const char*>(bytes.data() + offset), chunk, 0);
        if (sent == SOCKET_ERROR || sent == 0) {
            Close();
            return;
        }
        offset += static_cast<std::size_t>(sent);
    }
}

Result<std::size_t> TcpConnection::Receive(MutableByteView buffer) {
    if (!IsOpen() || buffer.empty()) return Result<std::size_t>::Success(0);

    const int length = static_cast<int>(std::min<std::size_t>(buffer.size(), INT_MAX));
    for (;;) {
        const int received = ::recv(
            socket_, reinterpret_cast<char*>(buffer.data()), length, 0);
        if (received > 0) {
            return Result<std::size_t>::Success(static_cast<std::size_t>(received));
        }
        if (received == 0) {
            Close();
            return Result<std::size_t>::Success(0);
        }

        const int error = WSAGetLastError();
        if (error == WSAEINTR) continue;
        Close();
        return Result<std::size_t>::Failure("recv failed: " + std::to_string(error));
    }
}

void TcpConnection::Close() {
    if (socket_ == INVALID_SOCKET) return;
    ::shutdown(socket_, SD_BOTH);
    ::closesocket(socket_);
    socket_ = INVALID_SOCKET;
}

}
