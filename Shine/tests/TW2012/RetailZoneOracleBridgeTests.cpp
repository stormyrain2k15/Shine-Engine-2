#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/RetailZoneOracleBridge.h"
#include "Protocol/TW2012/XorCipher.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <algorithm>
#include <array>

using namespace Shine;
using namespace Shine::Protocol;
using namespace Shine::Protocol::TW2012;

namespace {
ByteVector EncryptClientFrame(const Frame& frame, XorCipher& cipher) {
    auto encoded = EncodeFrame(frame);
    CHECK(encoded.ok());
    if (!encoded.ok()) return {};
    auto bytes = std::move(encoded).value();
    const auto probe = ProbeFrame(bytes);
    CHECK(probe.status == FrameProbeStatus::Ready);
    if (probe.status == FrameProbeStatus::Ready) {
        cipher.Apply(MutableByteView(bytes).subspan(probe.prefixBytes, probe.bodyBytes));
    }
    return bytes;
}

Result<Frame> DecryptClientFrame(ByteView wire, XorCipher& cipher) {
    auto bytes = ByteVector(wire.begin(), wire.end());
    const auto probe = ProbeFrame(bytes);
    if (probe.status != FrameProbeStatus::Ready) {
        return Result<Frame>::Failure("test frame was not complete");
    }
    cipher.Apply(MutableByteView(bytes).subspan(probe.prefixBytes, probe.bodyBytes));
    return DecodeFrame(bytes);
}
}

int main() {
    constexpr std::uint16_t seed = 172;

    ByteVector twPayload(kMapLoginRequestPayloadSize, 0);
    const char name[] = "LizzieBorden";
    std::copy(name, name + 12, twPayload.begin() + static_cast<std::ptrdiff_t>(kMapLoginCharacterIdOffset));
    std::fill(
        twPayload.begin() + static_cast<std::ptrdiff_t>(kMapLoginChecksumOffset),
        twPayload.end(),
        static_cast<Byte>('a'));

    std::array<Byte, kMapLoginChecksumSize> cnChecksums{};
    cnChecksums.fill(static_cast<Byte>('b'));

    XorCipher clientCipher(seed);
    const auto mapLoginWire = EncryptClientFrame(Frame{kMapLoginRequest.wire, twPayload}, clientCipher);
    const auto nextWire = EncryptClientFrame(Frame{kGameTimeRequest.wire, {}}, clientCipher);

    RetailZoneOracleBridge bridge(seed, cnChecksums);

    auto first = bridge.Push(ByteView(mapLoginWire).first(17));
    CHECK(first.ok());
    if (first.ok()) CHECK(first.value().empty());

    ByteVector remainder(mapLoginWire.begin() + 17, mapLoginWire.end());
    remainder.insert(remainder.end(), nextWire.begin(), nextWire.end());
    auto second = bridge.Push(remainder);
    CHECK(second.ok());
    if (!second.ok()) return FinishTests("TW2012RetailZoneOracleBridgeTests");

    CHECK(second.value().size() == mapLoginWire.size() + nextWire.size());
    CHECK(bridge.rewritten_map_login_count() == 1);

    const ByteView rewrittenMap(second.value().data(), mapLoginWire.size());
    const ByteView rewrittenNext(
        second.value().data() + static_cast<std::ptrdiff_t>(mapLoginWire.size()),
        nextWire.size());

    XorCipher retailZoneCipher(seed);
    auto decodedMap = DecryptClientFrame(rewrittenMap, retailZoneCipher);
    CHECK(decodedMap.ok());
    if (decodedMap.ok()) {
        CHECK(decodedMap.value().opcode == kMapLoginRequest.wire);
        CHECK(decodedMap.value().payload.size() == kMapLoginRequestPayloadSize);
        if (decodedMap.value().payload.size() == kMapLoginRequestPayloadSize) {
            CHECK(std::equal(
                decodedMap.value().payload.begin(),
                decodedMap.value().payload.begin() + static_cast<std::ptrdiff_t>(kMapLoginChecksumOffset),
                twPayload.begin()));
            CHECK(std::all_of(
                decodedMap.value().payload.begin() + static_cast<std::ptrdiff_t>(kMapLoginChecksumOffset),
                decodedMap.value().payload.end(),
                [](Byte value) { return value == static_cast<Byte>('b'); }));
        }
    }

    auto decodedNext = DecryptClientFrame(rewrittenNext, retailZoneCipher);
    CHECK(decodedNext.ok());
    if (decodedNext.ok()) {
        CHECK(decodedNext.value().opcode == kGameTimeRequest.wire);
        CHECK(decodedNext.value().payload.empty());
    }

    CHECK(std::equal(rewrittenNext.begin(), rewrittenNext.end(), nextWire.begin(), nextWire.end()));

    return FinishTests("TW2012RetailZoneOracleBridgeTests");
}
