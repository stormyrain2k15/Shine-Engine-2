#pragma once

#include "Protocol/Frame.h"
#include "Protocol/TW2012/MidPackets.h"
#include "Protocol/TW2012/ZoneS2SPackets.h"
#include "TW2012/Zone/Config.h"
#include "TW2012/Zone/WorldManagerClient.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Shine::TW2012::Zone {

class WorldManagerBootstrapClient {
public:
    explicit WorldManagerBootstrapClient(
        const Config& config,
        std::vector<Protocol::TW2012::MidMapInfo> localMidMaps = {});

    void Start();

    [[nodiscard]] Result<CharacterTransferResult> BeginCharacterTransfer(
        std::uint16_t playerHandle,
        const Protocol::TW2012::ZoneCharacterLoginKey& login);

private:
    struct ChannelState {
        std::mutex mutex;
        std::shared_ptr<Net::TcpConnection> connection;
        bool authenticated{};
    };

    [[nodiscard]] Result<bool> RunConnected(std::size_t channelIndex);
    [[nodiscard]] Result<bool> SendOnChannel(
        std::size_t channelIndex,
        const Protocol::Frame& frame);
    [[nodiscard]] Result<std::size_t> SendGameplayFrame(const Protocol::Frame& frame);
    [[nodiscard]] Result<Protocol::Frame> WaitTransferFrame(std::uint16_t playerHandle);
    bool RouteTransferFrame(const Protocol::Frame& frame);
    void PublishChannel(
        std::size_t channelIndex,
        std::shared_ptr<Net::TcpConnection> connection);
    void ClearChannel(std::size_t channelIndex);
    void ClearTransfer(std::uint16_t playerHandle);

    Config config_;
    std::vector<Protocol::TW2012::MidMapInfo> localMidMaps_;
    std::vector<std::shared_ptr<ChannelState>> channels_;
    std::atomic_bool started_{false};
    std::atomic<std::uint32_t> nextGameplayChannel_{0};

    std::mutex channelReadyMutex_;
    std::condition_variable channelReadyCv_;

    std::mutex transferMutex_;
    std::condition_variable transferCv_;
    std::unordered_set<std::uint16_t> pendingTransfers_;
    std::unordered_map<std::uint16_t, std::deque<Protocol::Frame>> transferFrames_;
};

}
