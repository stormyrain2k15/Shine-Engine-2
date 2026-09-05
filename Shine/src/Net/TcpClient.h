#pragma once

#include "Common/Result.h"
#include "Net/TcpConnection.h"

#include <cstdint>
#include <memory>
#include <string>

namespace Shine::Net {

[[nodiscard]] Result<std::unique_ptr<TcpConnection>> ConnectTcp(
    const std::string& host,
    std::uint16_t port);

}
