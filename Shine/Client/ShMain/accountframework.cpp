#include "accountframework.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"

#include <algorithm>
#include <cstddef>
#include <utility>

using namespace Shine::Protocol::TW2012;

namespace {

std::uint16_t ReadU16LE(Shine::ByteView bytes, std::size_t offset) {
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

bool AllowedPayload(Shine::ByteView payload) {
    return payload.size() == 2 && ReadU16LE(payload, 0) != 0;
}

Shine::ByteVector RetailTwVersionPayload() {
    return Shine::ByteVector{0xD8, 0x07, 0x01, 0x0A, 0x00};
}

Shine::ByteVector RetailTwXTrapPayload() {
    return Shine::ByteVector{
        0x1D,
        '3', '3', 'B', '5', '4', '3', 'B', '0', 'C', 'A', '6', 'E', '7', 'C',
        '4', '1', 'E', '5', 'D', '1', 'D', '0', '6', '5', '1', '3', '0', '7',
        0x00,
    };
}

} // namespace

AccountFrameWork::AccountFrameWork(SendSink sendSink)
    : sendSink_(std::move(sendSink)),
      versionPayload_(RetailTwVersionPayload()),
      xtrapPayload_(RetailTwXTrapPayload()) {}

void AccountFrameWork::OnConnected() {
    if (state_ != AccountState::Disconnected) {
        Fail("duplicate AccountFrameWork connection initialization");
        return;
    }

    error_.clear();
    receiveBuffer_.clear();
    worlds_.clear();
    worldTransfer_.reset();
    loginUserId_.fill(0);
    txCipher_.reset();
    state_ = AccountState::AwaitingSeed;
}

void AccountFrameWork::ProcessNetMsg(Shine::ByteView bytes) {
    if (state_ == AccountState::Failed || state_ == AccountState::Disconnected) return;

    receiveBuffer_.insert(receiveBuffer_.end(), bytes.begin(), bytes.end());

    while (!receiveBuffer_.empty()) {
        const auto probe = Shine::Protocol::ProbeFrame(receiveBuffer_);
        if (probe.status == Shine::Protocol::FrameProbeStatus::NeedMore) return;
        if (probe.status == Shine::Protocol::FrameProbeStatus::Invalid) {
            Fail(probe.error.empty() ? "invalid server frame" : probe.error);
            return;
        }
        if (receiveBuffer_.size() < probe.totalBytes) return;

        Shine::ByteVector encoded(
            receiveBuffer_.begin(),
            receiveBuffer_.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
        receiveBuffer_.erase(
            receiveBuffer_.begin(),
            receiveBuffer_.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));

        auto decoded = Shine::Protocol::DecodeFrame(encoded);
        if (!decoded.ok()) {
            Fail(decoded.error());
            return;
        }

        DispatchFrame(decoded.value());
        if (state_ == AccountState::Failed) return;
    }
}

bool AccountFrameWork::TryUserLogin(const TwLoginIdentity& identity) {
    return TryUserLogin(identity.username, identity.serial, identity.uid, identity.sid);
}

bool AccountFrameWork::TryUserLogin(std::string_view username,
                                    std::string_view serial,
                                    std::string_view uid,
                                    std::string_view sid) {
    if (state_ != AccountState::ReadyForLogin) {
        Fail("login attempted outside ReadyForLogin state");
        return false;
    }

    if (!NcUserLoginReq(username, serial, uid, sid)) return false;
    loginUserId_ = PackLoginUserId(username);
    state_ = AccountState::AwaitingLoginAck;
    return true;
}

bool AccountFrameWork::WorldSelectOk(std::uint8_t worldId) {
    if (state_ != AccountState::WorldSelect) {
        Fail("world selection attempted outside WorldSelect state");
        return false;
    }

    const auto found = std::find_if(worlds_.begin(), worlds_.end(), [worldId](const auto& world) {
        return world.id == worldId;
    });
    if (found == worlds_.end()) {
        Fail("selected world is not present in current world list");
        return false;
    }

    if (!NcUserWorldSelectReq(worldId)) return false;
    state_ = AccountState::AwaitingWorldSelectAck;
    return true;
}

void AccountFrameWork::SetVersionPayload(Shine::ByteVector payload) {
    versionPayload_ = std::move(payload);
}

void AccountFrameWork::SetXTrapPayload(Shine::ByteVector payload) {
    xtrapPayload_ = std::move(payload);
}

void AccountFrameWork::DispatchFrame(const Shine::Protocol::Frame& frame) {
    if (frame.opcode == kSeedAck.wire) {
        On_NC_MISC_SEED_ACK(frame);
        return;
    }
    if (frame.opcode == kVersionAllowedAck.wire) {
        On_NC_USER_CLIENT_RIGHTVERSION_CHECK_ACK(frame);
        return;
    }
    if (frame.opcode == kXTrapAck.wire) {
        On_NC_USER_XTRAP_ACK(frame);
        return;
    }
    if (frame.opcode == kLoginAck.wire) {
        On_NC_USER_LOGIN_ACK(frame);
        return;
    }
    if (frame.opcode == kLoginFailAck.wire) {
        On_NC_USER_LOGINFAIL_ACK(frame);
        return;
    }
    if (frame.opcode == kWorldStatusAck.wire) {
        On_NC_USER_WORLD_STATUS_ACK(frame);
        return;
    }
    if (frame.opcode == kWorldSelectAck.wire) {
        On_NC_USER_WORLDSELECT_ACK(frame);
        return;
    }

    Fail("unexpected TW2012 Login opcode");
}

void AccountFrameWork::On_NC_MISC_SEED_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != AccountState::AwaitingSeed) {
        Fail("seed ACK received outside AwaitingSeed state");
        return;
    }
    if (frame.payload.size() != 2) {
        Fail("TW2012 seed ACK must contain exactly two bytes");
        return;
    }

    const auto position = ReadU16LE(frame.payload, 0);
    if (position >= XorCipher::kTableSize) {
        Fail("TW2012 seed position is outside XOR table");
        return;
    }

    txCipher_.emplace(position);
    state_ = AccountState::AwaitingVersionAck;
    if (!NcUserVersionReq() && state_ != AccountState::Failed) {
        Fail("failed to send TW2012 version request");
    }
}

void AccountFrameWork::On_NC_USER_CLIENT_RIGHTVERSION_CHECK_ACK(
    const Shine::Protocol::Frame& frame) {
    if (state_ != AccountState::AwaitingVersionAck) {
        Fail("version ACK received outside AwaitingVersionAck state");
        return;
    }
    if (!AllowedPayload(frame.payload)) {
        Fail("TW2012 version request rejected");
        return;
    }

    state_ = AccountState::ReadyForLogin;
}

void AccountFrameWork::On_NC_USER_XTRAP_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != AccountState::AwaitingXTrapAck) {
        Fail("XTrap ACK received outside AwaitingXTrapAck state");
        return;
    }
    if (!AllowedPayload(frame.payload)) {
        Fail("TW2012 XTrap request rejected");
        return;
    }

    state_ = AccountState::WorldSelect;
}

void AccountFrameWork::On_NC_USER_LOGIN_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != AccountState::AwaitingLoginAck) {
        Fail("login ACK received outside AwaitingLoginAck state");
        return;
    }
    if (!ParseWorldList(frame.payload)) return;

    state_ = AccountState::AwaitingXTrapAck;
    if (!NcUserXtrapReq() && state_ != AccountState::Failed) {
        Fail("failed to send TW2012 XTrap request");
    }
}

void AccountFrameWork::On_NC_USER_LOGINFAIL_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != AccountState::AwaitingLoginAck) {
        Fail("login failure ACK received outside AwaitingLoginAck state");
        return;
    }
    if (frame.payload.size() != 2) {
        Fail("TW2012 login failure ACK must contain a two-byte error code");
        return;
    }

    Fail("TW2012 login rejected with error " + std::to_string(ReadU16LE(frame.payload, 0)));
}

void AccountFrameWork::On_NC_USER_WORLD_STATUS_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != AccountState::WorldSelect) {
        Fail("world status ACK received outside WorldSelect state");
        return;
    }
    (void)ParseWorldList(frame.payload);
}

void AccountFrameWork::On_NC_USER_WORLDSELECT_ACK(const Shine::Protocol::Frame& frame) {
    if (state_ != AccountState::AwaitingWorldSelectAck) {
        Fail("world select ACK received outside AwaitingWorldSelectAck state");
        return;
    }
    if (frame.payload.size() != kWorldSelectAckPayloadSize) {
        Fail("TW2012 world select ACK has invalid payload size");
        return;
    }

    WorldTransfer transfer;
    transfer.status = frame.payload[0];
    transfer.host = ReadFixedAscii(frame.payload, 1, kWorldHostWidth);
    transfer.port = ReadU16LE(frame.payload, 1 + kWorldHostWidth);
    transfer.userId = loginUserId_;

    const auto validationOffset = 1 + kWorldHostWidth + 2;
    std::copy_n(
        frame.payload.begin() + static_cast<std::ptrdiff_t>(validationOffset),
        transfer.validation.size(),
        transfer.validation.begin());

    if (transfer.host.empty() || transfer.port == 0) {
        Fail("TW2012 world select ACK contains an invalid transfer endpoint");
        return;
    }

    worldTransfer_ = std::move(transfer);
    state_ = AccountState::WorldTransferReady;
}

bool AccountFrameWork::ParseWorldList(Shine::ByteView payload) {
    if (payload.empty()) {
        Fail("TW2012 world list payload is empty");
        return false;
    }

    constexpr std::size_t entrySize = 1 + kWorldNameWidth + 1;
    const auto count = static_cast<std::size_t>(payload[0]);
    const auto expected = 1 + count * entrySize;
    if (payload.size() != expected) {
        Fail("TW2012 world list payload size does not match count");
        return false;
    }

    std::vector<AccountWorldEntry> parsed;
    parsed.reserve(count);

    std::size_t offset = 1;
    for (std::size_t i = 0; i < count; ++i) {
        AccountWorldEntry world;
        world.id = payload[offset];
        world.name = ReadFixedAscii(payload, offset + 1, kWorldNameWidth);
        world.status = payload[offset + 1 + kWorldNameWidth];
        parsed.push_back(std::move(world));
        offset += entrySize;
    }

    worlds_ = std::move(parsed);
    return true;
}

void AccountFrameWork::Fail(std::string message) {
    error_ = std::move(message);
    state_ = AccountState::Failed;
}
