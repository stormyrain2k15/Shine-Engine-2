#include "Protocol/FrameCodec.h"

#include <limits>

namespace Shine::Protocol {
namespace {

constexpr std::size_t kOpcodeBytes = 2;
constexpr std::size_t kMaxBodyBytes = std::numeric_limits<std::uint16_t>::max();

std::uint16_t ReadU16LE(const Byte* p) noexcept {
    return static_cast<std::uint16_t>(p[0]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8U);
}

void AppendU16LE(ByteVector& out, std::uint16_t value) {
    out.push_back(static_cast<Byte>(value & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
}

}

FrameProbe ProbeFrame(ByteView bytes) {
    if (bytes.empty()) {
        return {FrameProbeStatus::NeedMore, 0, 0, 0, {}};
    }

    std::size_t prefixBytes = 1;
    std::size_t bodyBytes = bytes[0];

    if (bytes[0] == 0) {
        prefixBytes = 3;
        if (bytes.size() < prefixBytes) {
            return {FrameProbeStatus::NeedMore, prefixBytes, 0, 0, {}};
        }
        bodyBytes = ReadU16LE(bytes.data() + 1);
    }

    if (bodyBytes < kOpcodeBytes) {
        return {FrameProbeStatus::Invalid, prefixBytes, bodyBytes,
                prefixBytes + bodyBytes, "frame body is shorter than the opcode"};
    }

    const std::size_t totalBytes = prefixBytes + bodyBytes;
    if (bytes.size() < totalBytes) {
        return {FrameProbeStatus::NeedMore, prefixBytes, bodyBytes, totalBytes, {}};
    }

    return {FrameProbeStatus::Ready, prefixBytes, bodyBytes, totalBytes, {}};
}

Result<Frame> DecodeFrame(ByteView encoded) {
    const auto probe = ProbeFrame(encoded);
    if (probe.status == FrameProbeStatus::NeedMore) {
        return Result<Frame>::Failure("incomplete frame");
    }
    if (probe.status == FrameProbeStatus::Invalid) {
        return Result<Frame>::Failure(probe.error);
    }
    if (encoded.size() != probe.totalBytes) {
        return Result<Frame>::Failure("DecodeFrame requires exactly one complete frame");
    }

    const Byte* body = encoded.data() + probe.prefixBytes;
    Frame frame;
    frame.opcode = ReadU16LE(body);
    frame.payload.assign(body + kOpcodeBytes, body + probe.bodyBytes);
    return Result<Frame>::Success(std::move(frame));
}

Result<ByteVector> EncodeFrame(const Frame& frame) {
    const std::size_t bodyBytes = kOpcodeBytes + frame.payload.size();
    if (bodyBytes > kMaxBodyBytes) {
        return Result<ByteVector>::Failure("frame body exceeds the 16-bit TW length limit");
    }

    ByteVector encoded;
    if (bodyBytes <= 0xFFU) {
        encoded.reserve(1 + bodyBytes);
        encoded.push_back(static_cast<Byte>(bodyBytes));
    } else {
        encoded.reserve(3 + bodyBytes);
        encoded.push_back(0);
        AppendU16LE(encoded, static_cast<std::uint16_t>(bodyBytes));
    }

    AppendU16LE(encoded, frame.opcode);
    encoded.insert(encoded.end(), frame.payload.begin(), frame.payload.end());
    return Result<ByteVector>::Success(std::move(encoded));
}

}
