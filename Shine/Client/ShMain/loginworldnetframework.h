#pragma once

#include "accountframework.h"
#include "NetMgr.h"

#include "Common/Bytes.h"
#include "Protocol/Frame.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

enum class LoginWorldState {
    Disconnected,
    AwaitingSeed,
    AwaitingLoginWorldAck,
    AwaitingGameTimeAck,
    CharacterSelect,
    Failed,
};

struct ClientAvatarInfo {
    std::int32_t charNo{};
    std::string name;
    std::uint16_t level{};
    std::uint8_t slot{};
    std::string map;
    std::uint8_t race{};
    std::uint8_t classId{};
    std::uint8_t gender{};
    std::uint8_t hair{};
    std::uint8_t hairColor{};
    std::uint8_t face{};
    std::string loginZone;
    std::int32_t x{};
    std::int32_t y{};
};

struct ClientGameTime {
    std::uint8_t hour{};
    std::uint8_t minute{};
    std::uint8_t second{};
};

class LoginWorldNetFrameWork {
public:
    using SendSink = Net::SendSink;

    explicit LoginWorldNetFrameWork(const WorldTransfer& transfer);
    LoginWorldNetFrameWork(const WorldTransfer& transfer, SendSink sendSink);
    LoginWorldNetFrameWork(const WorldTransfer& transfer, std::shared_ptr<Net> worldMgrNet);

    void OnConnected();
    void ProcessNetMsg(Shine::ByteView bytes);

    [[nodiscard]] const WorldTransfer& transfer() const noexcept { return transfer_; }
    [[nodiscard]] LoginWorldState state() const noexcept { return state_; }
    [[nodiscard]] std::uint16_t sessionHandle() const noexcept { return sessionHandle_; }
    [[nodiscard]] const std::vector<ClientAvatarInfo>& avatars() const noexcept { return avatars_; }
    [[nodiscard]] const std::optional<ClientGameTime>& gameTime() const noexcept { return gameTime_; }
    [[nodiscard]] const std::shared_ptr<Net>& worldMgrNet() const noexcept { return worldMgrNet_; }
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

private:
    void DispatchFrame(const Shine::Protocol::Frame& frame);
    void On_NC_MISC_SEED_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_USER_LOGINWORLD_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_MISC_GAMETIME_ACK(const Shine::Protocol::Frame& frame);

    bool NcUserLoginWorldReq();
    bool NcMiscGameTimeReq();
    bool ParseAvatarRoster(Shine::ByteView payload);
    void Fail(std::string message);

    WorldTransfer transfer_;
    std::shared_ptr<Net> worldMgrNet_;
    LoginWorldState state_{LoginWorldState::Disconnected};
    std::uint16_t sessionHandle_{};
    std::vector<ClientAvatarInfo> avatars_;
    std::optional<ClientGameTime> gameTime_;
    std::string error_;
};
