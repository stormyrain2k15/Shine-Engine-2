#pragma once

#include "accountframework.h"

#include "Common/Bytes.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/XorCipher.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

enum class LoginWorldState {
    Disconnected,
    AwaitingSeed,
    AwaitingLoginWorldAck,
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

class LoginWorldNetFrameWork {
public:
    using SendSink = std::function<void(Shine::ByteView)>;

    explicit LoginWorldNetFrameWork(const WorldTransfer& transfer);
    LoginWorldNetFrameWork(const WorldTransfer& transfer, SendSink sendSink);

    void OnConnected();
    void ProcessNetMsg(Shine::ByteView bytes);

    [[nodiscard]] const WorldTransfer& transfer() const noexcept { return transfer_; }
    [[nodiscard]] LoginWorldState state() const noexcept { return state_; }
    [[nodiscard]] std::uint16_t sessionHandle() const noexcept { return sessionHandle_; }
    [[nodiscard]] const std::vector<ClientAvatarInfo>& avatars() const noexcept { return avatars_; }
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

private:
    void DispatchFrame(const Shine::Protocol::Frame& frame);
    void On_NC_MISC_SEED_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_USER_LOGINWORLD_ACK(const Shine::Protocol::Frame& frame);

    bool NcUserLoginWorldReq();
    bool SendEncryptedFrame(std::uint16_t opcode, Shine::ByteVector payload);
    bool ParseAvatarRoster(Shine::ByteView payload);
    void Fail(std::string message);

    WorldTransfer transfer_;
    SendSink sendSink_;
    LoginWorldState state_{LoginWorldState::Disconnected};
    Shine::ByteVector receiveBuffer_;
    std::optional<Shine::Protocol::TW2012::XorCipher> txCipher_;
    std::uint16_t sessionHandle_{};
    std::vector<ClientAvatarInfo> avatars_;
    std::string error_;
};
