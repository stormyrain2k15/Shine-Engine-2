#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Net/TcpConnection.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/ItemDbPackets.h"
#include "TW2012/Zone/Config.h"

#include <memory>
#include <mutex>

namespace Shine::TW2012::Zone {

class CharacterServiceClient {
public:
    explicit CharacterServiceClient(const Config& config);

    [[nodiscard]] Result<Protocol::TW2012::ItemDbRelocateReply> Relocate(
        const Protocol::TW2012::ItemDbRelocateRequest& request);

private:
    void ResetLocked();
    [[nodiscard]] Result<bool> EnsureConnectedLocked();
    [[nodiscard]] Result<bool> SendFrameLocked(const Protocol::Frame& frame);
    [[nodiscard]] Result<Protocol::Frame> ReceiveFrameLocked();

    Config config_;
    std::unique_ptr<Net::TcpConnection> connection_;
    ByteVector pending_;
    std::mutex mutex_;
};

}
