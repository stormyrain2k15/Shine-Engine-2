#include "Protocol/TW2012/RetailZoneOracleBridge.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <utility>

namespace Shine::Protocol::TW2012 {
namespace {
constexpr std::size_t kMaximumFrameBytes = 3U + std::numeric_limits<std::uint16_t>::max();
}

RetailZoneOracleBridge::RetailZoneOracleBridge(
    std::uint16_t xorPosition,
    std::array<Byte, kMapLoginChecksumSize> replacementChecksums)
    : decryptCipher_(xorPosition),
      encryptCipher_(xorPosition),
      replacementChecksums_(std::move(replacementChecksums)) {}

Result<ByteVector> RetailZoneOracleBridge::Push(ByteView bytes) {
    pending_.insert(pending_.end(), bytes.begin(), bytes.end());
    ByteVector output;

    while (!pending_.empty()) {
        const auto probe = ProbeFrame(pending_);
        if (probe.status == FrameProbeStatus::Invalid) {
            return Result<ByteVector>::Failure(probe.error);
        }
        if (probe.status == FrameProbeStatus::NeedMore) {
            if (pending_.size() > kMaximumFrameBytes) {
                return Result<ByteVector>::Failure(
                    "retail Zone oracle bridge receive buffer exceeds maximum frame size");
            }
            break;
        }

        ByteVector plain(
            pending_.begin(),
            pending_.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
        pending_.erase(
            pending_.begin(),
            pending_.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));

        decryptCipher_.Apply(
            MutableByteView(plain).subspan(probe.prefixBytes, probe.bodyBytes));

        auto decoded = DecodeFrame(plain);
        if (!decoded.ok()) {
            return Result<ByteVector>::Failure(
                "retail Zone oracle bridge client frame decode failed: " + decoded.error());
        }

        if (decoded.value().opcode == kMapLoginRequest.wire) {
            if (decoded.value().payload.size() != kMapLoginRequestPayloadSize) {
                return Result<ByteVector>::Failure(
                    "retail Zone oracle bridge MAP_LOGIN_REQ payload is not 978 bytes");
            }
            std::copy(
                replacementChecksums_.begin(),
                replacementChecksums_.end(),
                decoded.value().payload.begin() + static_cast<std::ptrdiff_t>(kMapLoginChecksumOffset));

            auto reencoded = EncodeFrame(decoded.value());
            if (!reencoded.ok()) {
                return Result<ByteVector>::Failure(
                    "retail Zone oracle bridge MAP_LOGIN_REQ encode failed: " + reencoded.error());
            }
            plain = std::move(reencoded).value();
            ++rewrittenMapLoginCount_;
        }

        const auto outboundProbe = ProbeFrame(plain);
        if (outboundProbe.status != FrameProbeStatus::Ready ||
            outboundProbe.totalBytes != plain.size()) {
            return Result<ByteVector>::Failure(
                "retail Zone oracle bridge produced an invalid outbound frame");
        }

        encryptCipher_.Apply(
            MutableByteView(plain).subspan(outboundProbe.prefixBytes, outboundProbe.bodyBytes));
        output.insert(output.end(), plain.begin(), plain.end());
    }

    return Result<ByteVector>::Success(std::move(output));
}

}
