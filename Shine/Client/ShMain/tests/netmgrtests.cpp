#include "NetMgr.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/XorCipher.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

namespace {

using Shine::Byte;
using Shine::ByteVector;
using Shine::ByteView;
using Shine::Protocol::Frame;
using Shine::Protocol::TW2012::XorCipher;
using namespace Shine::Protocol::TW2012;

#define CHECK(expr)                                                                            \
    do {                                                                                       \
        if (!(expr)) {                                                                         \
            std::cerr << "CHECK failed: " #expr " at " << __FILE__ << ':' << __LINE__ << '\n'; \
            std::exit(1);                                                                      \
        }                                                                                      \
    } while (false)

std::size_t PrefixBytes(const ByteVector& encoded) {
    CHECK(!encoded.empty());
    return encoded[0] == 0 ? 3U : 1U;
}

Frame DecodeClientFrame(ByteVector encoded, XorCipher& cipher) {
    const auto prefixBytes = PrefixBytes(encoded);
    CHECK(encoded.size() > prefixBytes);
    cipher.Apply(Shine::MutableByteView(
        encoded.data() + static_cast<std::ptrdiff_t>(prefixBytes),
        encoded.size() - prefixBytes));
    auto decoded = Shine::Protocol::DecodeFrame(encoded);
    CHECK(decoded.ok());
    return std::move(decoded).value();
}

ByteVector ServerFrame(std::uint16_t opcode, ByteVector payload = {}) {
    auto encoded = Shine::Protocol::EncodeFrame(Frame{opcode, std::move(payload)});
    CHECK(encoded.ok());
    return std::move(encoded).value();
}

void TestCipherPositionPersistsAcrossSends() {
    std::vector<ByteVector> writes;
    Net net([&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    constexpr std::uint16_t seed = 177;
    CHECK(net.SetXorPosition(seed));
    CHECK(net.SendFrame(kLoginWorldRequest.wire, ByteVector{1, 2, 3}));
    CHECK(net.SendFrame(kCharacterLoginRequest.wire, ByteVector{2}));
    CHECK(writes.size() == 2);

    // Retail TW leaves the one-byte frame length in plaintext.
    CHECK(writes[0][0] == 5);
    CHECK(writes[1][0] == 3);

    XorCipher verifier(seed);
    auto first = DecodeClientFrame(writes[0], verifier);
    CHECK(first.opcode == kLoginWorldRequest.wire);
    CHECK(first.payload == ByteVector({1, 2, 3}));

    auto second = DecodeClientFrame(writes[1], verifier);
    CHECK(second.opcode == kCharacterLoginRequest.wire);
    CHECK(second.payload == ByteVector({2}));
}

void TestExtendedFramePrefixRemainsPlaintext() {
    std::vector<ByteVector> writes;
    Net net([&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    constexpr std::uint16_t seed = 55;
    CHECK(net.SetXorPosition(seed));
    ByteVector payload(300, 0x5A);
    CHECK(net.SendFrame(kMapLoginRequest.wire, payload));
    CHECK(writes.size() == 1);

    // body = opcode(2) + payload(300) = 302 = 0x012E.
    CHECK(writes[0].size() == 305);
    CHECK(writes[0][0] == 0);
    CHECK(writes[0][1] == 0x2E);
    CHECK(writes[0][2] == 0x01);

    XorCipher verifier(seed);
    const auto decoded = DecodeClientFrame(writes[0], verifier);
    CHECK(decoded.opcode == kMapLoginRequest.wire);
    CHECK(decoded.payload == payload);
}

void TestIncomingFrameBufferPersistsAcrossPartialReads() {
    Net net([](ByteView) {});
    const auto encoded = ServerFrame(kLoginWorldAck.wire, ByteVector{0x34, 0x12, 0});
    CHECK(encoded.size() > 2);

    auto first = net.PushIncoming(ByteView(encoded.data(), 2));
    CHECK(first.ok());
    CHECK(first.value().empty());

    auto second = net.PushIncoming(ByteView(encoded.data() + 2, encoded.size() - 2));
    CHECK(second.ok());
    CHECK(second.value().size() == 1);
    CHECK(second.value()[0].opcode == kLoginWorldAck.wire);
    CHECK(second.value()[0].payload == ByteVector({0x34, 0x12, 0}));
}

void TestNetMgrOwnsWorldManagerNet() {
    NetMgr mgr;
    CHECK(mgr.Init());

    auto world = std::make_shared<Net>([](ByteView) {});
    mgr.SetWorldMgr(world);
    CHECK(mgr.WorldMgr() == world.get());
    CHECK(mgr.WorldMgrShared() == world);

    mgr.Update(1.0f);
    mgr.Terminate();
    CHECK(mgr.WorldMgr() == nullptr);
}

} // namespace

int main() {
    TestCipherPositionPersistsAcrossSends();
    TestExtendedFramePrefixRemainsPlaintext();
    TestIncomingFrameBufferPersistsAcrossPartialReads();
    TestNetMgrOwnsWorldManagerNet();
    std::cout << "NETMGR_TESTS=PASS\n";
    return 0;
}
