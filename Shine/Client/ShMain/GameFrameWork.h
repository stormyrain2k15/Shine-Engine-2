#pragma once

#include "NetMgr.h"

#include "Common/Bytes.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/BriefInfoPackets.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

enum class GameFrameWorkState {
    Active,
    Failed,
};

enum class PostHandoffWorldOptionsState {
    NotStarted,
    AwaitingShortcutSizeAck,
    AwaitingWindowPositionAck,
    AwaitingAuxAck,
    Complete,
};

struct ClientTargetInfo {
    std::uint8_t unknown0{};
    std::uint16_t handle{};
    std::uint32_t currentHp{};
    std::uint32_t maxHp{};
    std::uint32_t currentSp{};
    std::uint32_t maxSp{};
    std::uint8_t unknown19{};
    std::uint16_t unknown20{};
};

struct ClientAbStateUpdate {
    std::uint16_t handle{};
    Shine::Protocol::TW2012::AbStateInformation info{};
};

class GameFrameWork {
public:
    GameFrameWork(
        std::shared_ptr<Net> zoneNet,
        std::shared_ptr<Net> worldMgrNet,
        Shine::Protocol::TW2012::MapLoginAck mapLogin);
    GameFrameWork(
        std::shared_ptr<Net> zoneNet,
        std::shared_ptr<Net> worldMgrNet,
        Shine::Protocol::TW2012::MapLoginAck mapLogin,
        std::vector<Shine::Protocol::Frame> deferredWorldFrames);

    void ProcessZoneNetMsg(Shine::ByteView bytes);
    void ProcessWorldMgrNetMsg(Shine::ByteView bytes);
    [[nodiscard]] bool RequestPostHandoffWorldOptions();
    [[nodiscard]] bool RequestTarget(std::uint16_t handle);

    [[nodiscard]] GameFrameWorkState state() const noexcept { return state_; }
    [[nodiscard]] const std::shared_ptr<Net>& ZoneNetShared() const noexcept { return m_spZoneNet; }
    [[nodiscard]] const std::shared_ptr<Net>& WorldMgrNetShared() const noexcept { return m_spWorldMgrNet; }

    [[nodiscard]] std::uint16_t characterHandle() const noexcept { return mapLogin_.characterHandle; }
    [[nodiscard]] std::uint32_t x() const noexcept { return mapLogin_.x; }
    [[nodiscard]] std::uint32_t y() const noexcept { return mapLogin_.y; }
    [[nodiscard]] const auto& parameterData() const noexcept { return mapLogin_.parameterData; }
    [[nodiscard]] bool postHandoffWorldOptionsRequested() const noexcept {
        return postHandoffWorldOptionsState_ != PostHandoffWorldOptionsState::NotStarted;
    }
    [[nodiscard]] bool postHandoffWorldOptionsComplete() const noexcept {
        return postHandoffWorldOptionsState_ == PostHandoffWorldOptionsState::Complete;
    }
    [[nodiscard]] PostHandoffWorldOptionsState postHandoffWorldOptionsState() const noexcept {
        return postHandoffWorldOptionsState_;
    }

    [[nodiscard]] const std::vector<Shine::Protocol::Frame>& zoneFrames() const noexcept {
        return zoneFrames_;
    }
    [[nodiscard]] const Shine::Protocol::Frame* firstWorldPopulationFrame() const noexcept;
    [[nodiscard]] const std::vector<Shine::Protocol::TW2012::BriefInfoRegenMob>& visibleMobs() const noexcept {
        return visibleMobs_;
    }
    [[nodiscard]] const std::optional<ClientTargetInfo>& targetInfo() const noexcept {
        return targetInfo_;
    }
    [[nodiscard]] const std::vector<ClientAbStateUpdate>& abStateUpdates() const noexcept {
        return abStateUpdates_;
    }
    [[nodiscard]] const std::vector<Shine::Protocol::Frame>& worldMgrFrames() const noexcept {
        return worldMgrFrames_;
    }
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

private:
    void HandleZoneFrame(const Shine::Protocol::Frame& frame);
    void HandlePostHandoffWorldOptionFrame(const Shine::Protocol::Frame& frame);
    bool SendWorldFrame(std::uint16_t opcode);
    void Fail(std::string message);

    std::shared_ptr<Net> m_spZoneNet;
    std::shared_ptr<Net> m_spWorldMgrNet;
    Shine::Protocol::TW2012::MapLoginAck mapLogin_;
    GameFrameWorkState state_{GameFrameWorkState::Active};
    PostHandoffWorldOptionsState postHandoffWorldOptionsState_{
        PostHandoffWorldOptionsState::NotStarted};
    std::vector<Shine::Protocol::Frame> zoneFrames_;
    std::vector<Shine::Protocol::TW2012::BriefInfoRegenMob> visibleMobs_;
    std::optional<ClientTargetInfo> targetInfo_;
    std::vector<ClientAbStateUpdate> abStateUpdates_;
    std::vector<Shine::Protocol::Frame> worldMgrFrames_;
    std::string error_;
};
