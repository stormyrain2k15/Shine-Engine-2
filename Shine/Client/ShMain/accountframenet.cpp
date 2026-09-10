#include "accountframework.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"

#include <algorithm>
#include <utility>

using namespace Shine::Protocol::TW2012;

namespace {

bool IsAscii(std::string_view value) {
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return ch <= 0x7FU;
    });
}

bool AppendFixedAscii(Shine::ByteVector& out, std::string_view value, std::size_t width) {
    if (value.size() > width || !IsAscii(value)) return false;
    out.insert(out.end(), value.begin(), value.end());
    out.insert(out.end(), width - value.size(), 0);
    return true;
}

} // namespace

bool AccountFrameWork::NcUserVersionReq() {
    return SendEncryptedFrame(kVersionRequest.wire, versionPayload_);
}

bool AccountFrameWork::NcUserXtrapReq() {
    return SendEncryptedFrame(kXTrapRequest.wire, xtrapPayload_);
}

bool AccountFrameWork::NcUserLoginReq(std::string_view username,
                                      std::string_view serial,
                                      std::string_view uid,
                                      std::string_view sid) {
    Shine::ByteVector payload;
    payload.reserve(kLoginPayloadSize);

    if (!AppendFixedAscii(payload, username, kUsernameWidth) ||
        !AppendFixedAscii(payload, serial, kSerialWidth) ||
        !AppendFixedAscii(payload, uid, kUidWidth) ||
        !AppendFixedAscii(payload, sid, kSidWidth)) {
        Fail("TW2012 login identity exceeds fixed field width or is not ASCII");
        return false;
    }

    if (payload.size() != kLoginPayloadSize) {
        Fail("TW2012 login payload did not pack to exactly 100 bytes");
        return false;
    }

    return SendEncryptedFrame(kTwLoginRequest.wire, std::move(payload));
}

bool AccountFrameWork::NcUserWorldStatusReq() {
    if (state_ != AccountState::WorldSelect) {
        Fail("world status request attempted outside WorldSelect state");
        return false;
    }
    return SendEncryptedFrame(kWorldStatusRequest.wire, {});
}

bool AccountFrameWork::NcUserWorldSelectReq(std::uint8_t worldId) {
    return SendEncryptedFrame(kWorldSelectRequest.wire, Shine::ByteVector{worldId});
}

bool AccountFrameWork::SendEncryptedFrame(std::uint16_t opcode, Shine::ByteVector payload) {
    if (!txCipher_.has_value()) {
        Fail("cannot send encrypted TW2012 frame before seed negotiation");
        return false;
    }
    if (!sendSink_) {
        Fail("AccountFrameWork has no network send sink");
        return false;
    }

    auto encoded = Shine::Protocol::EncodeFrame(
        Shine::Protocol::Frame{opcode, std::move(payload)});
    if (!encoded.ok()) {
        Fail(encoded.error());
        return false;
    }

    auto wire = std::move(encoded).value();
    txCipher_->Apply(wire);
    sendSink_(wire);
    return true;
}
