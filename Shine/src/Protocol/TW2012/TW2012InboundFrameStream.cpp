#include "Protocol/TW2012/TW2012InboundFrameStream.h"

#include "Protocol/FrameCodec.h"

#include <limits>

namespace Shine::Protocol::TW2012 {
namespace {
constexpr std::size_t kMaxFrameBytes = 3U + std::numeric_limits<std::uint16_t>::max();
}

TW2012InboundFrameStream::TW2012InboundFrameStream(std::uint16_t initialPosition)
    : cipher_(initialPosition) {}

Result<std::vector<Protocol::Frame>> TW2012InboundFrameStream::Push(ByteView bytes) {
    buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());
    std::vector<Protocol::Frame> frames;

    while (!buffer_.empty()) {
        const auto probe = Protocol::ProbeFrame(buffer_);
        if (probe.status == Protocol::FrameProbeStatus::Invalid) {
            return Result<std::vector<Protocol::Frame>>::Failure(probe.error);
        }
        if (probe.status == Protocol::FrameProbeStatus::NeedMore) {
            if (buffer_.size() > kMaxFrameBytes) {
                return Result<std::vector<Protocol::Frame>>::Failure(
                    "TW2012 receive buffer exceeds maximum frame size");
            }
            break;
        }

        ByteVector encoded(
            buffer_.begin(),
            buffer_.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
        cipher_.Apply(MutableByteView(encoded).subspan(probe.prefixBytes, probe.bodyBytes));

        auto decoded = Protocol::DecodeFrame(encoded);
        if (!decoded.ok()) {
            return Result<std::vector<Protocol::Frame>>::Failure(decoded.error());
        }

        frames.push_back(std::move(decoded).value());
        buffer_.erase(
            buffer_.begin(),
            buffer_.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
    }

    return Result<std::vector<Protocol::Frame>>::Success(std::move(frames));
}

}
