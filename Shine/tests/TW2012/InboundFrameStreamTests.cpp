#include "TestSupport.h"
#include "Protocol/TW2012/TW2012InboundFrameStream.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/XorCipher.h"

namespace {
Shine::ByteVector EncryptClientFrame(const Shine::Protocol::Frame& frame,
                                     Shine::Protocol::TW2012::XorCipher& cipher) {
    auto encoded = Shine::Protocol::EncodeFrame(frame);
    CHECK(encoded.ok());
    if (!encoded.ok()) return {};
    auto bytes = std::move(encoded).value();
    const auto probe = Shine::Protocol::ProbeFrame(bytes);
    CHECK(probe.status == Shine::Protocol::FrameProbeStatus::Ready);
    if (probe.status == Shine::Protocol::FrameProbeStatus::Ready) {
        cipher.Apply(Shine::MutableByteView(bytes).subspan(probe.prefixBytes, probe.bodyBytes));
    }
    return bytes;
}
}

int main() {
    using namespace Shine;
    using namespace Shine::Protocol;
    using namespace Shine::Protocol::TW2012;
    using Shine::Protocol::TW2012::TW2012InboundFrameStream;

    constexpr std::uint16_t seed = 291;
    XorCipher encrypt(seed);
    TW2012InboundFrameStream stream(seed);

    const Frame first{0x0C01, ByteVector{0x10, 0x20, 0x30}};
    const Frame second{0x0C3D, ByteVector(300, 0x41)};
    const auto firstWire = EncryptClientFrame(first, encrypt);
    const auto secondWire = EncryptClientFrame(second, encrypt);

    auto r1 = stream.Push(ByteView(firstWire).first(2));
    CHECK(r1.ok());
    if (r1.ok()) CHECK(r1.value().empty());

    ByteVector middle(firstWire.begin() + 2, firstWire.end());
    middle.insert(middle.end(), secondWire.begin(), secondWire.begin() + 50);
    auto r2 = stream.Push(middle);
    CHECK(r2.ok());
    if (r2.ok()) {
        CHECK(r2.value().size() == 1);
        if (r2.value().size() == 1) {
            CHECK(r2.value()[0].opcode == first.opcode);
            CHECK(r2.value()[0].payload == first.payload);
        }
    }

    auto r3 = stream.Push(ByteView(secondWire).subspan(50));
    CHECK(r3.ok());
    if (r3.ok()) {
        CHECK(r3.value().size() == 1);
        if (r3.value().size() == 1) {
            CHECK(r3.value()[0].opcode == second.opcode);
            CHECK(r3.value()[0].payload == second.payload);
        }
    }

    XorCipher multiEncrypt(seed);
    TW2012InboundFrameStream multi(seed);
    auto a = EncryptClientFrame(Frame{0x0C04, {}}, multiEncrypt);
    auto b = EncryptClientFrame(Frame{0x0C1B, {}}, multiEncrypt);
    a.insert(a.end(), b.begin(), b.end());
    auto rm = multi.Push(a);
    CHECK(rm.ok());
    if (rm.ok()) {
        CHECK(rm.value().size() == 2);
        if (rm.value().size() == 2) {
            CHECK(rm.value()[0].opcode == 0x0C04);
            CHECK(rm.value()[1].opcode == 0x0C1B);
        }
    }

    TW2012InboundFrameStream malformed(0);
    auto bad = malformed.Push(ByteVector{0x01, 0x00});
    CHECK(!bad.ok());

    return FinishTests("TW2012InboundFrameStreamTests");
}
