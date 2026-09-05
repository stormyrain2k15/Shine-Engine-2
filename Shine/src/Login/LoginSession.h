#pragma once

#include "Login/AccountRepository.h"
#include "Login/WorldDirectory.h"
#include "Net/IConnection.h"
#include "Protocol/Frame.h"

#include <cstdint>
#include <functional>
#include <string>

namespace Shine::Login {

enum class LoginSessionState {
    Connected,
    SeedSent,
    VersionAccepted,
    AwaitingLogin,
    Authenticated,
    WorldListSent,
    Closed
};

class LoginSession {
public:
    using SeedProvider = std::function<std::uint16_t()>;
    using DiagnosticSink = std::function<void(const std::string&)>;

    LoginSession(Net::IConnection& connection,
                 IAccountRepository& accounts,
                 const WorldDirectory& worlds,
                 SeedProvider seedProvider,
                 DiagnosticSink diagnostics = {});

    void OnConnected();
    void OnFrame(const Protocol::Frame& frame);

    [[nodiscard]] LoginSessionState state() const noexcept { return state_; }
    [[nodiscard]] std::uint32_t accountId() const noexcept { return accountId_; }

private:
    void HandleVersion();
    void HandleXTrap();
    void HandleLogin(const Protocol::Frame& frame);
    void HandleWorldStatus();
    bool SendFrame(std::uint16_t opcode, ByteVector payload);
    void RejectProtocol(const std::string& reason);
    void Log(const std::string& message) const;

    Net::IConnection& connection_;
    IAccountRepository& accounts_;
    const WorldDirectory& worlds_;
    SeedProvider seedProvider_;
    DiagnosticSink diagnostics_;
    LoginSessionState state_{LoginSessionState::Connected};
    std::uint32_t accountId_{};
};

}
