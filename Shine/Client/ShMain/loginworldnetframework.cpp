#include "loginworldnetframework.h"

#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"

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

LoginWorldNetFrameWork::LoginWorldNetFrameWork(const WorldTransfer& transfer)
    : transfer_(transfer), worldMgrNet_(std::make_shared<Net>(SendSink{})) {}

LoginWorldNetFrameWork::LoginWorldNetFrameWork(const WorldTransfer& transfer, SendSink sendSink)
    : transfer_(transfer), worldMgrNet_(std::make_shared<Net>(std::move(sendSink))) {}

LoginWorldNetFrameWork::LoginWorldNetFrameWork(
    const WorldTransfer& transfer,
    std::shared_ptr<Net> worldMgrNet)
    : transfer_(transfer), worldMgrNet_(std::move(worldMgrNet)) {}

void LoginWorldNetFrameWork::OnConnected() {
    if (state_ != LoginWorldState::Disconnected) {
        Fail("duplicate LoginWorldNetFrameWork connection initialization");
        return;
    }
    if (!worldMgrNet_) {
        Fail("LoginWorldNetFrameWork has no WorldManager Net");
        return;
    }

    error_.clear();
    worldMgrNet_->ResetStream();
    sessionHandle_ = 0;
    avatars_.clear();
    gameTime_.reset();
    state_ = LoginWorldState::AwaitingSeed;
}

void LoginWorldNetFrameWork::ProcessNetMsg(Shine::ByteView bytes) {
    if (state_ == LoginWorldState::Disconnected || state_ == LoginWorldState::Failed) return;
    if (!worldMgrNet_) {
        Fail("LoginWorldNetFrameWork lost its WorldManager Net");
        return;
    }

    auto frames = worldMgrNet_->PushIncoming(bytes);
    if (!frames.ok()) {
        Fail(frames.error());
        return;
    }

    for (const auto& frame : frames.value()) {
        DispatchFrame(frame);
        if (state_ == LoginWorldState::Failed) return;
    }
}

void LoginWorldNetFrameWork::DispatchFrame(const Shine::Protocol::Frame& frame) {
    if (frame.opcode == kSeedAck.wire) {
        On_NC_MISC_SEED_ACK(frame);
        return;
    }
    if (frame.opcode == kLoginWorldAck.wire) {
        On_NC_USER_LOGINWORLD_ACK(frame);
        return;
    }
    if (frame.opcode == kGameTimeAck.wire) {
        On_NC_MISC_GAMETIME_ACK(frame);
        return;
    }

    Fail("unexpected TW2012 WorldManager opcode");
}

void LoginWorldNetFrameWork::On_NC_MISC_SEED_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != LoginWorldState::AwaitingSeed) {
        Fail("WorldManager seed ACK received outside AwaitingSeed state");
        return;
    }
    if (frame.payload.size() != 2) {
        Fail("TW2012 WorldManager seed ACK must contain exactly two bytes");
        return;
    }
    if (!worldMgrNet_) {
        Fail("LoginWorldNetFrameWork has no WorldManager Net");
        return;
    }

    const auto position = ReadU16LE(frame.payload, 0);
    if (!worldMgrNet_->SetXorPosition(position)) {
        Fail(worldMgrNet_->error());
        return;
    }

    if (!NcUserLoginWorldReq()) return;
    state_ = LoginWorldState::AwaitingLoginWorldAck;
}

void LoginWorldNetFrameWork::On_NC_USER_LOGINWORLD_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != LoginWorldState::AwaitingLoginWorldAck) {
        Fail("LOGINWORLD_ACK received outside AwaitingLoginWorldAck state");
        return;
    }

    if (!ParseAvatarRoster(frame.payload)) return;
    if (!NcMiscGameTimeReq()) return;
    state_ = LoginWorldState::AwaitingGameTimeAck;
}

void LoginWorldNetFrameWork::On_NC_MISC_GAMETIME_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != LoginWorldState::AwaitingGameTimeAck) {
        Fail("GAMETIME_ACK received outside AwaitingGameTimeAck state");
        return;
    }
    if (frame.payload.size() != 3) {
        Fail("TW2012 GAMETIME_ACK must contain exactly three bytes");
        return;
    }

    gameTime_ = ClientGameTime{frame.payload[0], frame.payload[1], frame.payload[2]};
    state_ = LoginWorldState::CharacterSelect;
}

bool LoginWorldNetFrameWork::NcUserLoginWorldReq() {
    Shine::ByteVector payload;
    payload.reserve(kLoginWorldPayloadSize);
    payload.insert(payload.end(), transfer_.userId.begin(), transfer_.userId.end());
    payload.insert(payload.end(), transfer_.validation.begin(), transfer_.validation.end());

    if (payload.size() != kLoginWorldPayloadSize) {
        Fail("TW2012 LOGINWORLD_REQ payload did not pack to exactly 82 bytes");
        return false;
    }
    if (!worldMgrNet_) {
        Fail("LoginWorldNetFrameWork has no WorldManager Net");
        return false;
    }
    if (!worldMgrNet_->SendFrame(kLoginWorldRequest.wire, std::move(payload))) {
        Fail(worldMgrNet_->error());
        return false;
    }
    return true;
}

bool LoginWorldNetFrameWork::NcMiscGameTimeReq() {
    if (!worldMgrNet_) {
        Fail("LoginWorldNetFrameWork has no WorldManager Net");
        return false;
    }
    if (!worldMgrNet_->SendFrame(kGameTimeRequest.wire, {})) {
        Fail(worldMgrNet_->error());
        return false;
    }
    return true;
}

bool LoginWorldNetFrameWork::ParseAvatarRoster(Shine::ByteView payload) {
    constexpr std::size_t headerSize = 3;
    constexpr std::size_t avatarRecordSize = 125;
    constexpr std::size_t maxAvatarCount = 5;

    if (payload.size() < headerSize) {
        Fail("TW2012 LOGINWORLD_ACK roster is shorter than its three-byte header");
        return false;
    }

    const auto sessionHandle = ReadU16LE(payload, 0);
    const auto count = static_cast<std::size_t>(payload[2]);
    if (payload[2] == 0xFFU) {
        Fail("TW2012 LOGINWORLD_ACK reported CharacterService failure");
        return false;
    }
    if (count > maxAvatarCount) {
        Fail("TW2012 LOGINWORLD_ACK avatar count exceeds five");
        return false;
    }

    const auto expectedSize = headerSize + count * avatarRecordSize;
    if (payload.size() != expectedSize) {
        Fail("TW2012 LOGINWORLD_ACK roster size does not match avatar count");
        return false;
    }

    std::vector<ClientAvatarInfo> parsed;
    parsed.reserve(count);

    for (std::size_t i = 0; i < count; ++i) {
        const auto base = headerSize + i * avatarRecordSize;
        ClientAvatarInfo avatar;
        avatar.charNo = static_cast<std::int32_t>(ReadU32LE(payload, base));
        avatar.name = ReadFixedAscii(payload, base + 4, 20);
        avatar.level = ReadU16LE(payload, base + 24);
        avatar.slot = payload[base + 26];
        avatar.map = ReadFixedAscii(payload, base + 27, 12);

        const auto look = payload[base + 44];
        avatar.race = static_cast<std::uint8_t>(look & 0x03U);
        avatar.classId = static_cast<std::uint8_t>((look >> 2U) & 0x1FU);
        avatar.gender = static_cast<std::uint8_t>((look >> 7U) & 0x01U);
        avatar.hair = payload[base + 45];
        avatar.hairColor = payload[base + 46];
        avatar.face = payload[base + 47];
        avatar.loginZone = ReadFixedAscii(payload, base + 95, 12);
        avatar.x = static_cast<std::int32_t>(ReadU32LE(payload, base + 107));
        avatar.y = static_cast<std::int32_t>(ReadU32LE(payload, base + 111));

        if (avatar.charNo <= 0 || avatar.name.empty()) {
            Fail("TW2012 LOGINWORLD_ACK contains an invalid avatar record");
            return false;
        }
        parsed.push_back(std::move(avatar));
    }

    sessionHandle_ = sessionHandle;
    avatars_ = std::move(parsed);
    return true;
}

void LoginWorldNetFrameWork::Fail(std::string message) {
    error_ = std::move(message);
    state_ = LoginWorldState::Failed;
}
