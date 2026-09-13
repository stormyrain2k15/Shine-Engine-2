#include "zoneloginnetframework.h"

#include "Protocol/TW2012/Opcodes.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <utility>

using namespace Shine::Protocol::TW2012;

namespace {

std::uint16_t ReadU16LE(Shine::ByteView bytes, std::size_t offset) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(bytes[offset]) |
        (static_cast<std::uint16_t>(bytes[offset + 1]) << 8U));
}

std::uint32_t ReadU32LE(Shine::ByteView bytes, std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(bytes[offset]) |
           (static_cast<std::uint32_t>(bytes[offset + 1]) << 8U) |
           (static_cast<std::uint32_t>(bytes[offset + 2]) << 16U) |
           (static_cast<std::uint32_t>(bytes[offset + 3]) << 24U);
}

} // namespace

ZoneLoginNetFrameWork::ZoneLoginNetFrameWork(
    const ZoneTransfer& transfer,
    Shine::ByteVector checksum,
    SendSink sendSink)
    : transfer_(transfer),
      checksum_(std::move(checksum)),
      zoneNet_(std::make_shared<Net>(std::move(sendSink))) {}

ZoneLoginNetFrameWork::ZoneLoginNetFrameWork(
    const ZoneTransfer& transfer,
    Shine::ByteVector checksum,
    std::shared_ptr<Net> zoneNet)
    : transfer_(transfer), checksum_(std::move(checksum)), zoneNet_(std::move(zoneNet)) {}

void ZoneLoginNetFrameWork::OnConnected() {
    if (state_ != ZoneLoginState::Disconnected) {
        Fail("duplicate ZoneLoginNetFrameWork connection initialization");
        return;
    }
    if (!zoneNet_) {
        Fail("ZoneLoginNetFrameWork has no Zone Net");
        return;
    }
    if (checksum_.size() != kMapLoginChecksumSize) {
        Fail("TW2012 MAP_LOGIN checksum block must be exactly 960 bytes");
        return;
    }
    if (transfer_.characterId.empty() || transfer_.characterId.size() > kMapLoginCharacterIdSize) {
        Fail("TW2012 MAP_LOGIN character id must contain 1 to 16 bytes");
        return;
    }

    error_.clear();
    mapLogin_.reset();
    mapLoginError_ = 0;
    wrongDataFileIndex_.reset();
    zoneNet_->ResetStream();
    state_ = ZoneLoginState::AwaitingSeed;
}

void ZoneLoginNetFrameWork::ProcessNetMsg(Shine::ByteView bytes) {
    if (state_ == ZoneLoginState::Disconnected || state_ == ZoneLoginState::Failed) return;
    if (!zoneNet_) {
        Fail("ZoneLoginNetFrameWork lost its Zone Net");
        return;
    }

    auto frames = zoneNet_->PushIncoming(bytes);
    if (!frames.ok()) {
        Fail(frames.error());
        return;
    }

    for (const auto& frame : frames.value()) {
        DispatchFrame(frame);
        if (state_ == ZoneLoginState::Failed) return;
    }
}

void ZoneLoginNetFrameWork::DispatchFrame(const Shine::Protocol::Frame& frame) {
    if (frame.opcode == kSeedAck.wire) {
        On_NC_MISC_SEED_ACK(frame);
        return;
    }
    if (frame.opcode == kMapLoginAck.wire) {
        On_NC_MAP_LOGIN_ACK(frame);
        return;
    }
    if (frame.opcode == kMapLoginFailAck.wire) {
        On_NC_MAP_LOGINFAIL_ACK(frame);
        return;
    }

    Fail("unexpected TW2012 ZoneLogin opcode");
}

void ZoneLoginNetFrameWork::On_NC_MISC_SEED_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != ZoneLoginState::AwaitingSeed) {
        Fail("Zone seed ACK received outside AwaitingSeed state");
        return;
    }
    if (frame.payload.size() != 2) {
        Fail("TW2012 Zone seed ACK must contain exactly two bytes");
        return;
    }
    if (!zoneNet_) {
        Fail("ZoneLoginNetFrameWork has no Zone Net");
        return;
    }

    const auto position = ReadU16LE(frame.payload, 0);
    if (!zoneNet_->SetXorPosition(position)) {
        Fail(zoneNet_->error());
        return;
    }
    if (!NcMapLoginReq()) return;
    state_ = ZoneLoginState::AwaitingMapLoginAck;
}

void ZoneLoginNetFrameWork::On_NC_MAP_LOGIN_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != ZoneLoginState::AwaitingMapLoginAck) {
        Fail("MAP_LOGIN_ACK received outside AwaitingMapLoginAck state");
        return;
    }
    if (frame.payload.size() != kMapLoginAckPayloadSize) {
        Fail("TW2012 MAP_LOGIN_ACK payload must be exactly 238 bytes");
        return;
    }

    MapLoginAck ack;
    ack.characterHandle = ReadU16LE(frame.payload, kMapLoginAckCharacterHandleOffset);
    std::copy_n(
        frame.payload.begin() + static_cast<std::ptrdiff_t>(kMapLoginAckParameterOffset),
        ack.parameterData.size(),
        ack.parameterData.begin());
    ack.x = ReadU32LE(frame.payload, kMapLoginAckCoordinateOffset);
    ack.y = ReadU32LE(frame.payload, kMapLoginAckCoordinateOffset + 4);

    mapLogin_ = std::move(ack);
    state_ = ZoneLoginState::MapLoginAccepted;
    if (!NcMapLoginComplete()) return;
    state_ = ZoneLoginState::MapLoginCompleteSent;
}

void ZoneLoginNetFrameWork::On_NC_MAP_LOGINFAIL_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != ZoneLoginState::AwaitingMapLoginAck) {
        Fail("MAP_LOGINFAIL_ACK received outside AwaitingMapLoginAck state");
        return;
    }
    if (frame.payload.size() != 3) {
        Fail("TW2012 MAP_LOGINFAIL_ACK payload must be exactly three bytes");
        return;
    }

    mapLoginError_ = ReadU16LE(frame.payload, 0);
    if (mapLoginError_ == 0x0147U) {
        wrongDataFileIndex_ = frame.payload[2];
        Fail(
            "TW2012 MAP_LOGIN failed with error code " + std::to_string(mapLoginError_) +
            " at protected SHN index " + std::to_string(*wrongDataFileIndex_));
        return;
    }

    wrongDataFileIndex_.reset();
    Fail("TW2012 MAP_LOGIN failed with error code " + std::to_string(mapLoginError_));
}

bool ZoneLoginNetFrameWork::NcMapLoginReq() {
    if (!zoneNet_) {
        Fail("ZoneLoginNetFrameWork has no Zone Net");
        return false;
    }

    Shine::ByteVector payload(kMapLoginRequestPayloadSize, 0);
    payload[kMapLoginWorldManagerHandleOffset] =
        static_cast<Shine::Byte>(transfer_.worldManagerHandle & 0xFFU);
    payload[kMapLoginWorldManagerHandleOffset + 1] =
        static_cast<Shine::Byte>((transfer_.worldManagerHandle >> 8U) & 0xFFU);

    std::copy(
        transfer_.characterId.begin(),
        transfer_.characterId.end(),
        payload.begin() + static_cast<std::ptrdiff_t>(kMapLoginCharacterIdOffset));
    std::copy(
        checksum_.begin(),
        checksum_.end(),
        payload.begin() + static_cast<std::ptrdiff_t>(kMapLoginChecksumOffset));

    if (!zoneNet_->SendFrame(kMapLoginRequest.wire, std::move(payload))) {
        Fail(zoneNet_->error());
        return false;
    }
    return true;
}

bool ZoneLoginNetFrameWork::NcMapLoginComplete() {
    if (!zoneNet_) {
        Fail("ZoneLoginNetFrameWork has no Zone Net");
        return false;
    }
    if (!zoneNet_->SendFrame(kMapLoginComplete.wire, Shine::ByteVector(32, 0))) {
        Fail(zoneNet_->error());
        return false;
    }
    return true;
}

void ZoneLoginNetFrameWork::Fail(std::string message) {
    error_ = std::move(message);
    state_ = ZoneLoginState::Failed;
}
