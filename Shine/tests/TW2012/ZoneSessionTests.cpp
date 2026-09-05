#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/XorCipher.h"
#include "TW2012/Zone/PlayerSession.h"

using namespace Shine;
using namespace Shine::Protocol;
using namespace Shine::Protocol::TW2012;
using Shine::TW2012::Zone::PlayerSession;

namespace {
ByteVector EncryptClientFrame(std::uint16_t seed, const Frame& frame) {
    auto encoded = EncodeFrame(frame);
    CHECK(encoded.ok());
    if (!encoded.ok()) return {};

    auto bytes = std::move(encoded).value();
    const auto probe = ProbeFrame(bytes);
    CHECK(probe.status == FrameProbeStatus::Ready);
    XorCipher cipher(seed);
    cipher.Apply(MutableByteView(bytes).subspan(probe.prefixBytes, probe.bodyBytes));
    return bytes;
}
}

int main() {
    constexpr std::uint16_t seed = 42;
    PlayerSession session(seed);

    auto started = session.Start();
    CHECK(started.ok());
    if (started.ok()) {
        CHECK(started.value() == ByteVector({0x04, 0x07, 0x08, 0x2A, 0x00}));
        CHECK(session.seeded());
    }

    const Frame mapLogin{kMapLoginRequest.wire, ByteVector{0xAA, 0xBB, 0xCC}};
    auto encryptedMapLogin = EncryptClientFrame(seed, mapLogin);

    const ByteView firstHalf(encryptedMapLogin.data(), 2);
    auto partial = session.Push(firstHalf);
    CHECK(partial.ok());
    if (partial.ok()) {
        CHECK(partial.value().outboundBytes.empty());
        CHECK(partial.value().frames.empty());
    }

    const ByteView secondHalf(
        encryptedMapLogin.data() + 2,
        encryptedMapLogin.size() - 2);
    auto decoded = session.Push(secondHalf);
    CHECK(decoded.ok());
    if (decoded.ok()) {
        CHECK(decoded.value().outboundBytes.empty());
        CHECK(decoded.value().frames.size() == 1);
        if (decoded.value().frames.size() == 1) {
            CHECK(decoded.value().frames[0].opcode == kMapLoginRequest.wire);
            CHECK(decoded.value().frames[0].payload == mapLogin.payload);
        }
    }

    PlayerSession notStarted(seed);
    auto beforeStart = notStarted.Push(encryptedMapLogin);
    CHECK(!beforeStart.ok());

    return FinishTests("TW2012ZoneSessionTests");
}
