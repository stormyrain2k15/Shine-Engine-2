#pragma once

#include "Common/Bytes.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/XorCipher.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

enum class AccountState {
    Disconnected,
    AwaitingSeed,
    AwaitingVersionAck,
    AwaitingXTrapAck,
    ReadyForLogin,
    AwaitingLoginAck,
    WorldSelect,
    AwaitingWorldSelectAck,
    WorldTransferReady,
    Failed,
};

struct AccountWorldEntry {
    std::uint8_t id{};
    std::string name;
    std::uint8_t status{};
};

struct WorldTransfer {
    std::uint8_t status{};
    std::string host;
    std::uint16_t port{};
    std::array<Shine::Byte, Shine::Protocol::TW2012::kWillLoginUserIdWidth> userId{};
    std::array<Shine::Byte, Shine::Protocol::TW2012::kWillLoginValidationWidth> validation{};
};

class AccountFrameWork {
public:
    using SendSink = std::function<void(Shine::ByteView)>;

    explicit AccountFrameWork(SendSink sendSink);

    void OnConnected();
    void ProcessNetMsg(Shine::ByteView bytes);

    bool TryUserLogin(const Shine::Protocol::TW2012::TwLoginIdentity& identity);
    bool TryUserLogin(std::string_view username,
                      std::string_view serial,
                      std::string_view uid,
                      std::string_view sid);
    bool WorldSelectOk(std::uint8_t worldId);

    bool NcUserVersionReq();
    bool NcUserXtrapReq();
    bool NcUserLoginReq(std::string_view username,
                        std::string_view serial,
                        std::string_view uid,
                        std::string_view sid);
    bool NcUserWorldStatusReq();
    bool NcUserWorldSelectReq(std::uint8_t worldId);

    void SetVersionPayload(Shine::ByteVector payload);
    void SetXTrapPayload(Shine::ByteVector payload);

    [[nodiscard]] AccountState state() const noexcept { return state_; }
    [[nodiscard]] const std::vector<AccountWorldEntry>& worlds() const noexcept { return worlds_; }
    [[nodiscard]] const std::optional<WorldTransfer>& worldTransfer() const noexcept {
        return worldTransfer_;
    }
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

private:
    void DispatchFrame(const Shine::Protocol::Frame& frame);

    void On_NC_MISC_SEED_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_USER_CLIENT_RIGHTVERSION_CHECK_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_USER_XTRAP_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_USER_LOGIN_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_USER_LOGINFAIL_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_USER_WORLD_STATUS_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_USER_WORLDSELECT_ACK(const Shine::Protocol::Frame& frame);

    bool SendEncryptedFrame(std::uint16_t opcode, Shine::ByteVector payload);
    bool ParseWorldList(Shine::ByteView payload);
    void Fail(std::string message);

    SendSink sendSink_;
    AccountState state_{AccountState::Disconnected};
    Shine::ByteVector receiveBuffer_;
    Shine::ByteVector versionPayload_;
    Shine::ByteVector xtrapPayload_;
    std::optional<Shine::Protocol::TW2012::XorCipher> txCipher_;
    std::vector<AccountWorldEntry> worlds_;
    std::optional<WorldTransfer> worldTransfer_;
    std::array<Shine::Byte, Shine::Protocol::TW2012::kWillLoginUserIdWidth> loginUserId_{};
    std::string error_;
};
