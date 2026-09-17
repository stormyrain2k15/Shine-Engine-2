#pragma once

#include "Net/IConnection.h"
#include "Protocol/Frame.h"
#include "TW2012/Login/AccountRepository.h"
#include "TW2012/Login/WorldDirectory.h"
#include "TW2012/Login/WorldTransferBroker.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace Shine::TW2012::Login {
class Session {
public:
    using DiagnosticSink = std::function<void(const std::string&)>;

    Session(Net::IConnection& connection,
            IAccountRepository& accounts,
            const WorldDirectory& worlds,
            std::uint16_t xorPosition,
            DiagnosticSink diagnostics = {},
            IWorldTransferBroker* transfers = nullptr,
            std::uint16_t clientHandle = 0);

    void OnConnected();
    void OnTransportBytesReceived(std::size_t bytes);
    void OnFrame(const Protocol::Frame& frame);

    [[nodiscard]] bool authenticated() const noexcept { return authenticated_; }
    [[nodiscard]] std::uint32_t accountId() const noexcept { return accountId_; }
    [[nodiscard]] std::uint16_t clientHandle() const noexcept { return clientHandle_; }

private:
    enum class ClientGeneration {
        Unknown,
        TW2012,
        Ara2016,
        TAW2009,
        BrightKingdom2006,
        Shine2005,
    };

    void HandleAra2016VersionCheck(const Protocol::Frame& frame);
    void CaptureAra2016RegionalLogin(const Protocol::Frame& frame);
    void HandleLogin(const Protocol::Frame& frame);
    void HandleWorldSelect(const Protocol::Frame& frame);
    void SendWorldList(std::uint16_t opcode);
    bool SendFrame(std::uint16_t opcode, ByteVector payload);
    void CloseProtocol(const std::string& reason);
    void Log(const std::string& message) const;

    Net::IConnection& connection_;
    IAccountRepository& accounts_;
    const WorldDirectory& worlds_;
    std::uint16_t xorPosition_{};
    DiagnosticSink diagnostics_;
    IWorldTransferBroker* transfers_{};
    std::uint16_t clientHandle_{};
    ClientGeneration clientGeneration_{ClientGeneration::Unknown};
    bool connected_{false};
    bool authenticated_{false};
    bool closed_{false};
    std::uint32_t accountId_{};
    std::string authenticatedUserId_;
    std::string authenticatedSpawnApps_;
};
}
