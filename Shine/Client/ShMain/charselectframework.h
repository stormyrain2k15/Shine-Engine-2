#pragma once

#include "NetMgr.h"
#include "loginworldnetframework.h"

#include "Protocol/Frame.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

enum class CharSelectState {
    Ready,
    AwaitingLoginAck,
    ZoneTransferReady,
    Failed,
};

struct ZoneTransfer {
    std::string host;
    std::uint16_t port{};
    std::uint8_t slot{};
    std::int32_t charNo{};
    std::uint16_t worldManagerHandle{};
    std::string characterId;
};

class CharSelectFrameWork {
public:
    CharSelectFrameWork(
        std::shared_ptr<Net> worldMgrNet,
        std::uint16_t sessionHandle,
        std::vector<ClientAvatarInfo> avatars);

    [[nodiscard]] bool SelectSlot(std::uint8_t slot);
    void ProcessNetMsg(Shine::ByteView bytes);

    [[nodiscard]] CharSelectState state() const noexcept { return state_; }
    [[nodiscard]] std::uint16_t sessionHandle() const noexcept { return sessionHandle_; }
    [[nodiscard]] const std::vector<ClientAvatarInfo>& avatars() const noexcept { return avatars_; }
    [[nodiscard]] const std::optional<ZoneTransfer>& zoneTransfer() const noexcept {
        return zoneTransfer_;
    }
    [[nodiscard]] std::uint16_t loginError() const noexcept { return loginError_; }
    [[nodiscard]] const std::vector<Shine::Protocol::Frame>& deferredWorldFrames() const noexcept {
        return deferredWorldFrames_;
    }
    [[nodiscard]] const std::shared_ptr<Net>& worldMgrNet() const noexcept { return worldMgrNet_; }
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

private:
    void DispatchFrame(const Shine::Protocol::Frame& frame);
    void On_NC_CHAR_LOGIN_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_CHAR_LOGINFAIL_ACK(const Shine::Protocol::Frame& frame);
    void Fail(std::string message);

    std::shared_ptr<Net> worldMgrNet_;
    std::uint16_t sessionHandle_{};
    std::vector<ClientAvatarInfo> avatars_;
    CharSelectState state_{CharSelectState::Ready};
    std::optional<std::uint8_t> selectedSlot_;
    std::optional<std::int32_t> selectedCharNo_;
    std::optional<ZoneTransfer> zoneTransfer_;
    std::uint16_t loginError_{};
    std::vector<Shine::Protocol::Frame> deferredWorldFrames_;
    std::string error_;
};
