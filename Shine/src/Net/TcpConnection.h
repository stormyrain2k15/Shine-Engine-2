#pragma once

#include "Common/Result.h"
#include "Net/IConnection.h"

#include <winsock2.h>

#include <cstddef>

namespace Shine::Net {

class TcpConnection final : public IConnection {
public:
    explicit TcpConnection(SOCKET socket) noexcept;
    ~TcpConnection() override;

    TcpConnection(const TcpConnection&) = delete;
    TcpConnection& operator=(const TcpConnection&) = delete;

    void Send(ByteView bytes) override;
    void Close() override;

    [[nodiscard]] Result<std::size_t> Receive(MutableByteView buffer);
    [[nodiscard]] bool IsOpen() const noexcept { return socket_ != INVALID_SOCKET; }

private:
    SOCKET socket_{INVALID_SOCKET};
};

}
