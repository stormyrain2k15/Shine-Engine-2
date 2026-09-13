#include "GameFrameWork.h"

#include "Protocol/TW2012/Opcodes.h"

#include <utility>

using namespace Shine::Protocol::TW2012;

GameFrameWork::GameFrameWork(
    std::shared_ptr<Net> zoneNet,
    std::shared_ptr<Net> worldMgrNet,
    Shine::Protocol::TW2012::MapLoginAck mapLogin)
    : GameFrameWork(
          std::move(zoneNet),
          std::move(worldMgrNet),
          std::move(mapLogin),
          {}) {}

GameFrameWork::GameFrameWork(
    std::shared_ptr<Net> zoneNet,
    std::shared_ptr<Net> worldMgrNet,
    Shine::Protocol::TW2012::MapLoginAck mapLogin,
    std::vector<Shine::Protocol::Frame> deferredWorldFrames)
    : m_spZoneNet(std::move(zoneNet)),
      m_spWorldMgrNet(std::move(worldMgrNet)),
      mapLogin_(std::move(mapLogin)),
      worldMgrFrames_(std::move(deferredWorldFrames)) {
    if (!m_spZoneNet || !m_spWorldMgrNet) {
        Fail("GameFrameWork requires both Zone and WorldManager Net objects");
    }
}

void GameFrameWork::ProcessZoneNetMsg(Shine::ByteView bytes) {
    if (state_ == GameFrameWorkState::Failed) return;
    if (!m_spZoneNet) {
        Fail("GameFrameWork lost its Zone Net");
        return;
    }

    auto frames = m_spZoneNet->PushIncoming(bytes);
    if (!frames.ok()) {
        Fail(frames.error());
        return;
    }

    for (auto& frame : frames.value()) {
        zoneFrames_.push_back(std::move(frame));
    }
}

const Shine::Protocol::Frame* GameFrameWork::firstWorldPopulationFrame() const noexcept {
    for (const auto& frame : zoneFrames_) {
        if (frame.opcode == kBriefInfoMob.wire) {
            return &frame;
        }
    }
    return nullptr;
}

void GameFrameWork::ProcessWorldMgrNetMsg(Shine::ByteView bytes) {
    if (state_ == GameFrameWorkState::Failed) return;
    if (!m_spWorldMgrNet) {
        Fail("GameFrameWork lost its WorldManager Net");
        return;
    }

    auto frames = m_spWorldMgrNet->PushIncoming(bytes);
    if (!frames.ok()) {
        Fail(frames.error());
        return;
    }

    for (auto& frame : frames.value()) {
        HandlePostHandoffWorldOptionFrame(frame);
        worldMgrFrames_.push_back(std::move(frame));
        if (state_ == GameFrameWorkState::Failed) return;
    }
}

bool GameFrameWork::RequestPostHandoffWorldOptions() {
    if (state_ == GameFrameWorkState::Failed ||
        postHandoffWorldOptionsState_ != PostHandoffWorldOptionsState::NotStarted) {
        return false;
    }

    if (!SendWorldFrame(kCharacterOptionShortcutSizeRequest.wire)) return false;
    postHandoffWorldOptionsState_ = PostHandoffWorldOptionsState::AwaitingShortcutSizeAck;
    return true;
}

void GameFrameWork::HandlePostHandoffWorldOptionFrame(const Shine::Protocol::Frame& frame) {
    switch (postHandoffWorldOptionsState_) {
    case PostHandoffWorldOptionsState::NotStarted:
    case PostHandoffWorldOptionsState::Complete:
        return;

    case PostHandoffWorldOptionsState::AwaitingShortcutSizeAck:
        if (frame.opcode != kCharacterOptionShortcutSizeAck.wire) return;
        if (frame.payload.size() != 25) {
            Fail("TW2012 0x7005 shortcut-size ACK must be exactly 25 bytes");
            return;
        }
        if (!SendWorldFrame(kCharacterOptionWindowPositionRequest.wire)) return;
        postHandoffWorldOptionsState_ = PostHandoffWorldOptionsState::AwaitingWindowPositionAck;
        return;

    case PostHandoffWorldOptionsState::AwaitingWindowPositionAck:
        if (frame.opcode != kCharacterOptionWindowPositionAck.wire) return;
        if (frame.payload.size() != 393) {
            Fail("TW2012 0x700D window-position ACK must be exactly 393 bytes");
            return;
        }
        if (!SendWorldFrame(kPostHandoffAuxRequest.wire)) return;
        postHandoffWorldOptionsState_ = PostHandoffWorldOptionsState::AwaitingAuxAck;
        return;

    case PostHandoffWorldOptionsState::AwaitingAuxAck:
        if (frame.opcode != kPostHandoffAuxAck.wire) return;
        if (frame.payload.size() != 4) {
            Fail("TW2012 0x7C07 post-handoff ACK must be exactly 4 bytes");
            return;
        }
        postHandoffWorldOptionsState_ = PostHandoffWorldOptionsState::Complete;
        return;
    }
}

bool GameFrameWork::SendWorldFrame(std::uint16_t opcode) {
    if (!m_spWorldMgrNet) {
        Fail("GameFrameWork has no WorldManager Net");
        return false;
    }
    if (!m_spWorldMgrNet->SendFrame(opcode, {})) {
        Fail(m_spWorldMgrNet->error());
        return false;
    }
    return true;
}

void GameFrameWork::Fail(std::string message) {
    error_ = std::move(message);
    state_ = GameFrameWorkState::Failed;
}
