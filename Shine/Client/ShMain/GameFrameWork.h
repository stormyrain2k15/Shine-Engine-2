#pragma once

#include "NetMgr.h"

#include "Common/Bytes.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/BriefInfoPackets.h"
#include "Protocol/TW2012/NpcMenuPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <array>
#include <cstddef>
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

struct ClientModeUpdate {
    std::uint16_t handle{};
    Shine::Byte mode{};
};

struct ClientStopUpdate {
    std::uint16_t handle{};
    std::uint32_t x{};
    std::uint32_t y{};
};

enum class ClientMovementKind : std::uint8_t {
    Walk,
    Run,
};

struct ClientMovementUpdate {
    ClientMovementKind kind{ClientMovementKind::Walk};
    std::uint16_t handle{};
    std::uint32_t fromX{};
    std::uint32_t fromY{};
    std::uint32_t toX{};
    std::uint32_t toY{};
    std::uint16_t speed{};
    Shine::Byte moveAttr{};
};

struct ClientAbStateUpdate {
    std::uint16_t handle{};
    Shine::Protocol::TW2012::AbStateInformation info{};
};

enum class ClientBattleAbStateChangeKind : std::uint8_t {
    Set,
    Reset,
};

struct ClientBattleAbStateChange {
    ClientBattleAbStateChangeKind kind{ClientBattleAbStateChangeKind::Set};
    std::uint16_t handle{};
    std::uint32_t stateId{};
};

struct ClientBattleAbStateInform {
    std::uint32_t stateId{};
    std::uint32_t keepMillis{};
};

struct ClientSkillObjectHitStart {
    std::uint16_t skillId{};
    std::uint16_t targetHandle{};
    std::uint16_t attackSequence{};
};

struct ClientSkillFieldHitStart {
    std::uint16_t skillId{};
    std::uint32_t x{};
    std::uint32_t y{};
    std::uint16_t attackSequence{};
};

struct ClientSkillDamageTarget {
    std::uint16_t handle{};
    std::array<Shine::Byte, 2U> flags{};
    std::uint32_t hpChange{};
    std::uint32_t restHp{};
    std::uint16_t hpChangeOrder{};
};

struct ClientSkillDamageEvent {
    std::uint16_t index{};
    std::uint16_t casterHandle{};
    std::vector<ClientSkillDamageTarget> targets;
};

struct ClientSkillCooldown {
    std::uint16_t skillId{};
    std::uint32_t cooldownValue{};
};

struct ClientItemPickAck {
    std::uint16_t itemId{};
    std::uint32_t lot{};
    std::uint16_t error{};
    std::uint16_t itemHandle{};
};

struct ClientNpcShopTable {
    Shine::Protocol::TW2012::NpcShopKind kind{Shine::Protocol::TW2012::NpcShopKind::Item};
    std::uint16_t npcHandle{};
    std::vector<Shine::Protocol::TW2012::NpcShopMenuEntry> entries;
};

struct ClientStorageOpenPage {
    std::uint8_t page{};
    std::array<Shine::Byte, 13U> raw{};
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
    [[nodiscard]] bool RequestNpcClick(std::uint16_t handle);
    [[nodiscard]] bool RequestNpcEndOfTrade() {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet) return false;
        if (!m_spZoneNet->SendFrame(Shine::Protocol::TW2012::kNpcEndOfTrade.wire, {})) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool RequestChangeMode(Shine::Byte mode) {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet) return false;
        if (!m_spZoneNet->SendFrame(
                Shine::Protocol::TW2012::kChangeModeRequest.wire,
                Shine::ByteVector{mode})) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool RequestStop(std::uint32_t x, std::uint32_t y) {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet) return false;
        Shine::ByteVector payload;
        payload.reserve(8U);
        const auto appendU32 = [&payload](std::uint32_t value) {
            payload.push_back(static_cast<Shine::Byte>(value & 0xFFU));
            payload.push_back(static_cast<Shine::Byte>((value >> 8U) & 0xFFU));
            payload.push_back(static_cast<Shine::Byte>((value >> 16U) & 0xFFU));
            payload.push_back(static_cast<Shine::Byte>((value >> 24U) & 0xFFU));
        };
        appendU32(x);
        appendU32(y);
        if (!m_spZoneNet->SendFrame(Shine::Protocol::TW2012::kStopRequest.wire, payload)) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool RequestMoveWalk(
        std::uint32_t fromX,
        std::uint32_t fromY,
        std::uint32_t toX,
        std::uint32_t toY,
        Shine::Byte moveAttr) {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet) return false;
        Shine::ByteVector payload;
        payload.reserve(17U);
        const auto appendU32 = [&payload](std::uint32_t value) {
            payload.push_back(static_cast<Shine::Byte>(value & 0xFFU));
            payload.push_back(static_cast<Shine::Byte>((value >> 8U) & 0xFFU));
            payload.push_back(static_cast<Shine::Byte>((value >> 16U) & 0xFFU));
            payload.push_back(static_cast<Shine::Byte>((value >> 24U) & 0xFFU));
        };
        appendU32(fromX);
        appendU32(fromY);
        appendU32(toX);
        appendU32(toY);
        payload.push_back(moveAttr);
        if (!m_spZoneNet->SendFrame(Shine::Protocol::TW2012::kMoveWalkRequest.wire, payload)) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool RequestMoveRun(
        std::uint32_t fromX,
        std::uint32_t fromY,
        std::uint32_t toX,
        std::uint32_t toY,
        Shine::Byte moveAttr) {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet) return false;
        Shine::ByteVector payload;
        payload.reserve(17U);
        const auto appendU32 = [&payload](std::uint32_t value) {
            payload.push_back(static_cast<Shine::Byte>(value & 0xFFU));
            payload.push_back(static_cast<Shine::Byte>((value >> 8U) & 0xFFU));
            payload.push_back(static_cast<Shine::Byte>((value >> 16U) & 0xFFU));
            payload.push_back(static_cast<Shine::Byte>((value >> 24U) & 0xFFU));
        };
        appendU32(fromX);
        appendU32(fromY);
        appendU32(toX);
        appendU32(toY);
        payload.push_back(moveAttr);
        if (!m_spZoneNet->SendFrame(Shine::Protocol::TW2012::kMoveRunRequest.wire, payload)) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool RequestSkillObjectCast(std::uint16_t skillId, std::uint16_t targetHandle) {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet) return false;
        Shine::ByteVector payload{
            static_cast<Shine::Byte>(skillId & 0xFFU),
            static_cast<Shine::Byte>((skillId >> 8U) & 0xFFU),
            static_cast<Shine::Byte>(targetHandle & 0xFFU),
            static_cast<Shine::Byte>((targetHandle >> 8U) & 0xFFU),
        };
        if (!m_spZoneNet->SendFrame(
                Shine::Protocol::TW2012::kBattleSkillObjectCastRequest.wire,
                payload)) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool RequestSkillFieldCast(
        std::uint16_t skillId,
        std::uint32_t x,
        std::uint32_t y) {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet) return false;
        Shine::ByteVector payload{
            static_cast<Shine::Byte>(skillId & 0xFFU),
            static_cast<Shine::Byte>((skillId >> 8U) & 0xFFU),
            static_cast<Shine::Byte>(x & 0xFFU),
            static_cast<Shine::Byte>((x >> 8U) & 0xFFU),
            static_cast<Shine::Byte>((x >> 16U) & 0xFFU),
            static_cast<Shine::Byte>((x >> 24U) & 0xFFU),
            static_cast<Shine::Byte>(y & 0xFFU),
            static_cast<Shine::Byte>((y >> 8U) & 0xFFU),
            static_cast<Shine::Byte>((y >> 16U) & 0xFFU),
            static_cast<Shine::Byte>((y >> 24U) & 0xFFU),
        };
        if (!m_spZoneNet->SendFrame(
                Shine::Protocol::TW2012::kBattleSkillFieldCastRequest.wire,
                payload)) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool RequestItemBuy(std::uint16_t itemId, std::uint32_t quantity) {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet) return false;
        Shine::ByteVector payload{
            static_cast<Shine::Byte>(itemId & 0xFFU),
            static_cast<Shine::Byte>((itemId >> 8U) & 0xFFU),
            static_cast<Shine::Byte>(quantity & 0xFFU),
            static_cast<Shine::Byte>((quantity >> 8U) & 0xFFU),
            static_cast<Shine::Byte>((quantity >> 16U) & 0xFFU),
            static_cast<Shine::Byte>((quantity >> 24U) & 0xFFU),
        };
        if (!m_spZoneNet->SendFrame(Shine::Protocol::TW2012::kItemBuyRequest.wire, payload)) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool RequestItemPick(std::uint16_t groundHandle) {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet ||
            groundHandle == 0U || groundHandle == 0xFFFFU) {
            return false;
        }
        Shine::ByteVector payload{
            static_cast<Shine::Byte>(groundHandle & 0xFFU),
            static_cast<Shine::Byte>((groundHandle >> 8U) & 0xFFU),
        };
        if (!m_spZoneNet->SendFrame(Shine::Protocol::TW2012::kItemPickRequest.wire, payload)) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool RequestItemRelocate(std::uint16_t sourceCell, std::uint16_t destinationCell) {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet) return false;
        Shine::ByteVector payload{
            static_cast<Shine::Byte>(sourceCell & 0xFFU),
            static_cast<Shine::Byte>((sourceCell >> 8U) & 0xFFU),
            static_cast<Shine::Byte>(destinationCell & 0xFFU),
            static_cast<Shine::Byte>((destinationCell >> 8U) & 0xFFU),
        };
        if (!m_spZoneNet->SendFrame(Shine::Protocol::TW2012::kItemRelocateRequest.wire, payload)) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool RequestItemEquip(std::uint8_t slot) {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet) return false;
        if (!m_spZoneNet->SendFrame(
                Shine::Protocol::TW2012::kItemEquipRequest.wire,
                Shine::ByteVector{slot})) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool RequestItemUse(std::uint16_t cell) {
        if (state_ == GameFrameWorkState::Failed || !m_spZoneNet) return false;
        Shine::ByteVector payload{
            static_cast<Shine::Byte>(cell & 0xFFU),
            static_cast<Shine::Byte>((cell >> 8U) & 0xFFU),
        };
        if (!m_spZoneNet->SendFrame(Shine::Protocol::TW2012::kItemUseRequest.wire, payload)) {
            Fail(m_spZoneNet->error());
            return false;
        }
        return true;
    }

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
    [[nodiscard]] const std::vector<ClientModeUpdate>& modeUpdates() const noexcept {
        return modeUpdates_;
    }
    [[nodiscard]] const std::vector<ClientStopUpdate>& stopUpdates() const noexcept {
        return stopUpdates_;
    }
    [[nodiscard]] const std::vector<ClientMovementUpdate>& movementUpdates() const noexcept {
        return movementUpdates_;
    }
    [[nodiscard]] const std::optional<ClientTargetInfo>& targetInfo() const noexcept {
        return targetInfo_;
    }
    [[nodiscard]] const std::optional<std::uint16_t>& npcMenuHandle() const noexcept {
        return npcMenuHandle_;
    }
    [[nodiscard]] const std::vector<ClientNpcShopTable>& npcShopTables() const noexcept {
        return npcShopTables_;
    }
    [[nodiscard]] const std::vector<ClientStorageOpenPage>& storageOpenPages() const noexcept {
        return storageOpenPages_;
    }
    [[nodiscard]] const std::vector<ClientAbStateUpdate>& abStateUpdates() const noexcept {
        return abStateUpdates_;
    }
    [[nodiscard]] const std::vector<ClientBattleAbStateChange>& battleAbStateChanges() const noexcept {
        return battleAbStateChanges_;
    }
    [[nodiscard]] const std::vector<ClientBattleAbStateInform>& battleAbStateInforms() const noexcept {
        return battleAbStateInforms_;
    }
    [[nodiscard]] std::size_t skillCastSuccessCount() const noexcept {
        return skillCastSuccessCount_;
    }
    [[nodiscard]] const std::vector<ClientSkillObjectHitStart>& skillObjectHitStarts() const noexcept {
        return skillObjectHitStarts_;
    }
    [[nodiscard]] const std::vector<ClientSkillFieldHitStart>& skillFieldHitStarts() const noexcept {
        return skillFieldHitStarts_;
    }
    [[nodiscard]] const std::vector<ClientSkillDamageEvent>& skillDamageEvents() const noexcept {
        return skillDamageEvents_;
    }
    [[nodiscard]] const std::vector<ClientSkillCooldown>& skillCooldowns() const noexcept {
        return skillCooldowns_;
    }
    [[nodiscard]] const std::vector<ClientItemPickAck>& itemPickAcks() const noexcept {
        return itemPickAcks_;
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
    std::vector<ClientModeUpdate> modeUpdates_;
    std::vector<ClientStopUpdate> stopUpdates_;
    std::vector<ClientMovementUpdate> movementUpdates_;
    std::optional<ClientTargetInfo> targetInfo_;
    std::optional<std::uint16_t> npcMenuHandle_;
    std::vector<ClientNpcShopTable> npcShopTables_;
    std::vector<ClientStorageOpenPage> storageOpenPages_;
    std::vector<ClientAbStateUpdate> abStateUpdates_;
    std::vector<ClientBattleAbStateChange> battleAbStateChanges_;
    std::vector<ClientBattleAbStateInform> battleAbStateInforms_;
    std::size_t skillCastSuccessCount_{};
    std::vector<ClientSkillObjectHitStart> skillObjectHitStarts_;
    std::vector<ClientSkillFieldHitStart> skillFieldHitStarts_;
    std::vector<ClientSkillDamageEvent> skillDamageEvents_;
    std::vector<ClientSkillCooldown> skillCooldowns_;
    std::vector<ClientItemPickAck> itemPickAcks_;
    std::vector<Shine::Protocol::Frame> worldMgrFrames_;
    std::string error_;
};
