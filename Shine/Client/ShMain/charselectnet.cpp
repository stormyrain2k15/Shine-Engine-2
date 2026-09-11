#include "charselectframework.h"

#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <algorithm>
#include <cstddef>
#include <utility>

using namespace Shine::Protocol::TW2012;

namespace {

std::uint16_t ReadU16LE(Shine::ByteView bytes, std::size_t offset) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(bytes[offset]) |
        (static_cast<std::uint16_t>(bytes[offset + 1]) << 8U));
}

std::string ReadFixedAscii(Shine::ByteView bytes, std::size_t offset, std::size_t width) {
    std::string value;
    value.reserve(width);
    for (std::size_t i = 0; i < width; ++i) {
        const auto ch = bytes[offset + i];
        if (ch == 0) break;
        value.push_back(static_cast<char>(ch));
    }
    return value;
}

} // namespace

CharSelectFrameWork::CharSelectFrameWork(
    std::shared_ptr<Net> worldMgrNet,
    std::uint16_t sessionHandle,
    std::vector<ClientAvatarInfo> avatars)
    : worldMgrNet_(std::move(worldMgrNet)),
      sessionHandle_(sessionHandle),
      avatars_(std::move(avatars)) {
    if (!worldMgrNet_) {
        Fail("CharSelectFrameWork has no WorldManager Net");
    }
}

bool CharSelectFrameWork::SelectSlot(std::uint8_t slot) {
    if (state_ != CharSelectState::Ready) {
        Fail("character selection attempted outside Ready state");
        return false;
    }
    if (!worldMgrNet_) {
        Fail("CharSelectFrameWork has no WorldManager Net");
        return false;
    }

    const auto found = std::find_if(avatars_.begin(), avatars_.end(), [slot](const auto& avatar) {
        return avatar.slot == slot;
    });
    if (found == avatars_.end()) {
        Fail("selected character slot is not present in current roster");
        return false;
    }

    if (!worldMgrNet_->SendFrame(kCharacterLoginRequest.wire, Shine::ByteVector{slot})) {
        Fail(worldMgrNet_->error());
        return false;
    }

    selectedSlot_ = slot;
    selectedCharNo_ = found->charNo;
    state_ = CharSelectState::AwaitingLoginAck;
    return true;
}

void CharSelectFrameWork::ProcessNetMsg(Shine::ByteView bytes) {
    if (state_ == CharSelectState::Failed || !worldMgrNet_) return;

    auto frames = worldMgrNet_->PushIncoming(bytes);
    if (!frames.ok()) {
        Fail(frames.error());
        return;
    }

    for (const auto& frame : frames.value()) {
        DispatchFrame(frame);
        if (state_ == CharSelectState::Failed) return;
    }
}

void CharSelectFrameWork::DispatchFrame(const Shine::Protocol::Frame& frame) {
    if (frame.opcode == kCharacterLoginAck.wire) {
        On_NC_CHAR_LOGIN_ACK(frame);
        return;
    }
    if (frame.opcode == kCharacterLoginFailAck.wire) {
        On_NC_CHAR_LOGINFAIL_ACK(frame);
        return;
    }

    if (state_ == CharSelectState::ZoneTransferReady) {
        deferredWorldFrames_.push_back(frame);
        return;
    }

    Fail("unexpected TW2012 CharSelect WorldManager opcode");
}

void CharSelectFrameWork::On_NC_CHAR_LOGIN_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != CharSelectState::AwaitingLoginAck) {
        Fail("CHAR_LOGIN_ACK received outside AwaitingLoginAck state");
        return;
    }
    if (!selectedSlot_.has_value() || !selectedCharNo_.has_value()) {
        Fail("CHAR_LOGIN_ACK received without selected character state");
        return;
    }
    if (frame.payload.size() != 18) {
        Fail("TW2012 CHAR_LOGIN_ACK payload must be exactly 18 bytes");
        return;
    }

    const auto selected = std::find_if(avatars_.begin(), avatars_.end(), [this](const auto& avatar) {
        return avatar.slot == *selectedSlot_ && avatar.charNo == *selectedCharNo_;
    });
    if (selected == avatars_.end() || selected->name.empty()) {
        Fail("selected character is missing from current roster");
        return;
    }

    ZoneTransfer transfer;
    transfer.host = ReadFixedAscii(frame.payload, 0, 16);
    transfer.port = ReadU16LE(frame.payload, 16);
    transfer.slot = *selectedSlot_;
    transfer.charNo = *selectedCharNo_;
    transfer.worldManagerHandle = sessionHandle_;
    transfer.characterId = selected->name.substr(0, kMapLoginCharacterIdSize);

    if (transfer.host.empty() || transfer.port == 0) {
        Fail("TW2012 CHAR_LOGIN_ACK contains an invalid Zone endpoint");
        return;
    }

    zoneTransfer_ = std::move(transfer);
    state_ = CharSelectState::ZoneTransferReady;
}

void CharSelectFrameWork::On_NC_CHAR_LOGINFAIL_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != CharSelectState::AwaitingLoginAck) {
        Fail("CHAR_LOGINFAIL_ACK received outside AwaitingLoginAck state");
        return;
    }
    if (frame.payload.size() != 2) {
        Fail("TW2012 CHAR_LOGINFAIL_ACK payload must be exactly two bytes");
        return;
    }

    loginError_ = ReadU16LE(frame.payload, 0);
    Fail("TW2012 character login rejected with error " + std::to_string(loginError_));
}

void CharSelectFrameWork::Fail(std::string message) {
    error_ = std::move(message);
    state_ = CharSelectState::Failed;
}
