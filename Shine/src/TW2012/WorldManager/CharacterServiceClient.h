#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Net/TcpConnection.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "TW2012/WorldManager/Config.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

namespace Shine::TW2012::WorldManager {

class CharacterServiceClient {
public:
    using DiagnosticSink = std::function<void(const std::string&)>;

    CharacterServiceClient(const Config& config, DiagnosticSink diagnostics = {});

    void Run();
    [[nodiscard]] bool ready() const noexcept { return ready_.load(); }
    [[nodiscard]] Result<ByteVector> List(
        std::uint16_t sessionHandle,
        std::uint32_t accountId);
    [[nodiscard]] Result<Protocol::Frame> Create(
        std::uint16_t sessionHandle,
        std::uint32_t accountId,
        std::uint8_t createWorld,
        std::uint8_t adminLevel,
        const Protocol::TW2012::AvatarCreateRequest& request);
    [[nodiscard]] Result<Protocol::TW2012::CharacterStateData> LoadState(
        std::uint16_t sessionHandle,
        std::int32_t charNo);

private:
    void Log(const std::string& message) const;
    void FailPending(const std::string& error);
    void ClearPendingLocked();

    Config config_;
    DiagnosticSink diagnostics_;
    std::atomic<bool> ready_{false};

    std::mutex requestMutex_;
    std::mutex stateMutex_;
    std::mutex sendMutex_;
    std::condition_variable responseCv_;
    std::shared_ptr<Net::TcpConnection> connection_;

    // Existing single-response requests (roster/create).
    std::optional<std::uint16_t> pendingSession_;
    std::optional<std::uint16_t> pendingExpectedOpcode_;
    std::optional<std::uint16_t> pendingAlternateOpcode_;
    std::optional<std::uint16_t> pendingResponseOpcode_;
    std::optional<ByteVector> pendingResponse_;

    // Original 2012 Character CHARDATA transaction: 0x1007, 0x1008, 0x1005.
    std::optional<std::uint16_t> pendingCharacterStateSession_;
    std::optional<Protocol::TW2012::CharacterBaseData> pendingCharacterBase_;
    std::optional<Protocol::TW2012::CharacterShapeData> pendingCharacterShape_;
    bool pendingCharacterStateAck_{false};

    std::string pendingError_;
};

}
