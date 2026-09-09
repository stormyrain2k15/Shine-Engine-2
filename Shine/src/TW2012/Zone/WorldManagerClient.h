#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Net/TcpConnection.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/ItemDbPackets.h"
#include "Protocol/TW2012/ZoneS2SPackets.h"
#include "TW2012/Zone/Config.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace Shine::TW2012::Zone {

struct CharacterTransferResult {
    Protocol::TW2012::CharacterRegisterNumberAck registration;
    Protocol::TW2012::CharacterStateData state;
    std::uint16_t worldManagerHandle{};
    std::vector<Protocol::TW2012::RoutedCharacterItemCommand> itemCommands;
};

class WorldManagerClient {
public:
    explicit WorldManagerClient(const Config& config);

    [[nodiscard]] Result<CharacterTransferResult> BeginCharacterTransfer(
        std::uint16_t playerHandle,
        const Protocol::TW2012::ZoneCharacterLoginKey& login);

private:
    [[nodiscard]] Result<bool> EnsureConnectedLocked();
    [[nodiscard]] Result<Protocol::Frame> ReceiveFrameLocked();
    [[nodiscard]] Result<bool> SendFrameLocked(const Protocol::Frame& frame);
    void ResetLocked();

    Config config_;
    std::mutex mutex_;
    std::unique_ptr<Net::TcpConnection> connection_;
    ByteVector pending_;
};

}
