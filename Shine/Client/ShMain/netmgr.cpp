#include "NetMgr.h"

#include "Protocol/FrameCodec.h"

#include <cstddef>
#include <utility>

namespace {

std::size_t TwFramePrefixBytes(const Shine::ByteVector& wire) noexcept {
    if (wire.empty()) return 0;
    return wire[0] == 0 ? 3U : 1U;
}

} // namespace

Net::Net(SendSink sendSink)
    : sendSink_(std::move(sendSink)) {}

void Net::ResetStream() {
    receiveBuffer_.clear();
    txCipher_.reset();
    error_.clear();
}

bool Net::SetXorPosition(std::uint16_t position) {
    if (position >= Shine::Protocol::TW2012::XorCipher::kTableSize) {
        Fail("TW2012 XOR position is outside table");
        return false;
    }
    txCipher_.emplace(position);
    error_.clear();
    return true;
}

bool Net::SendFrame(std::uint16_t opcode, Shine::ByteVector payload) {
    if (!txCipher_.has_value()) {
        Fail("cannot send TW2012 client frame before seed negotiation");
        return false;
    }
    if (!sendSink_) {
        Fail("Net has no send sink");
        return false;
    }

    auto encoded = Shine::Protocol::EncodeFrame(
        Shine::Protocol::Frame{opcode, std::move(payload)});
    if (!encoded.ok()) {
        Fail(encoded.error());
        return false;
    }

    auto wire = std::move(encoded).value();
    const auto prefixBytes = TwFramePrefixBytes(wire);
    if (prefixBytes == 0 || wire.size() <= prefixBytes) {
        Fail("encoded TW2012 frame is shorter than its length prefix and opcode");
        return false;
    }

    // Retail TW leaves the one-byte or extended three-byte frame-length prefix
    // in plaintext. Only the opcode + payload body participates in the rolling
    // 499-byte XOR stream, so prefix bytes must not advance cipher position.
    txCipher_->Apply(Shine::MutableByteView(
        wire.data() + static_cast<std::ptrdiff_t>(prefixBytes),
        wire.size() - prefixBytes));
    sendSink_(wire);
    return true;
}

Shine::Result<std::vector<Shine::Protocol::Frame>> Net::PushIncoming(Shine::ByteView bytes) {
    receiveBuffer_.insert(receiveBuffer_.end(), bytes.begin(), bytes.end());

    std::vector<Shine::Protocol::Frame> frames;
    for (;;) {
        if (receiveBuffer_.empty()) {
            return Shine::Result<std::vector<Shine::Protocol::Frame>>::Success(std::move(frames));
        }

        const auto probe = Shine::Protocol::ProbeFrame(receiveBuffer_);
        if (probe.status == Shine::Protocol::FrameProbeStatus::NeedMore) {
            return Shine::Result<std::vector<Shine::Protocol::Frame>>::Success(std::move(frames));
        }
        if (probe.status == Shine::Protocol::FrameProbeStatus::Invalid) {
            Fail(probe.error.empty() ? "invalid server frame" : probe.error);
            return Shine::Result<std::vector<Shine::Protocol::Frame>>::Failure(error_);
        }
        if (receiveBuffer_.size() < probe.totalBytes) {
            return Shine::Result<std::vector<Shine::Protocol::Frame>>::Success(std::move(frames));
        }

        Shine::ByteVector encoded(
            receiveBuffer_.begin(),
            receiveBuffer_.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
        receiveBuffer_.erase(
            receiveBuffer_.begin(),
            receiveBuffer_.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));

        auto decoded = Shine::Protocol::DecodeFrame(encoded);
        if (!decoded.ok()) {
            Fail(decoded.error());
            return Shine::Result<std::vector<Shine::Protocol::Frame>>::Failure(error_);
        }
        frames.push_back(std::move(decoded).value());
    }
}

void Net::Fail(std::string message) {
    error_ = std::move(message);
}

bool NetMgr::Init() noexcept {
    initialized_ = true;
    return true;
}

void NetMgr::Update(float currentTime) noexcept {
    (void)currentTime;
}

void NetMgr::Terminate() noexcept {
    worldMgr_.reset();
    initialized_ = false;
}

void NetMgr::SetWorldMgr(std::shared_ptr<Net> worldMgr) noexcept {
    worldMgr_ = std::move(worldMgr);
}

Net* NetMgr::WorldMgr() const noexcept {
    return worldMgr_.get();
}

const std::shared_ptr<Net>& NetMgr::WorldMgrShared() const noexcept {
    return worldMgr_;
}
