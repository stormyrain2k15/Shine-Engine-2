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
        worldMgrFrames_.push_back(std::move(frame));
    }
}

bool GameFrameWork::RequestPostHandoffWorldOptions() {
    if (state_ == GameFrameWorkState::Failed || postHandoffWorldOptionsRequested_) return false;
    if (!m_spWorldMgrNet) {
        Fail("GameFrameWork has no WorldManager Net");
        return false;
    }

    if (!m_spWorldMgrNet->SendFrame(kCharacterOptionShortcutSizeRequest.wire, {})) {
        Fail(m_spWorldMgrNet->error());
        return false;
    }
    if (!m_spWorldMgrNet->SendFrame(kCharacterOptionWindowPositionRequest.wire, {})) {
        Fail(m_spWorldMgrNet->error());
        return false;
    }
    if (!m_spWorldMgrNet->SendFrame(kPostHandoffAuxRequest.wire, {})) {
        Fail(m_spWorldMgrNet->error());
        return false;
    }

    postHandoffWorldOptionsRequested_ = true;
    return true;
}

void GameFrameWork::Fail(std::string message) {
    error_ = std::move(message);
    state_ = GameFrameWorkState::Failed;
}
