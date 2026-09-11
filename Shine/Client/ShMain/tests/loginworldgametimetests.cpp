#include "loginworldnetframework.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/XorCipher.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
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

ByteVector ServerFrame(std::uint16_t opcode, ByteVector payload = {}) {
    auto encoded = Shine::Protocol::EncodeFrame(Frame{opcode, std::move(payload)});
    CHECK(encoded.ok());
    return std::move(encoded).value();
}

Frame DecodeClientFrame(ByteVector encoded, XorCipher& cipher) {
    CHECK(!encoded.empty());
    const std::size_t prefixBytes = encoded[0] == 0 ? 3U : 1U;
    CHECK(encoded.size() > prefixBytes);
    cipher.Apply(Shine::MutableByteView(
        encoded.data() + static_cast<std::ptrdiff_t>(prefixBytes),
        encoded.size() - prefixBytes));
    auto decoded = Shine::Protocol::DecodeFrame(encoded);
    CHECK(decoded.ok());
    return std::move(decoded).value();
}

WorldTransfer MakeTransfer() {
    WorldTransfer transfer{};
    transfer.status = static_cast<std::uint8_t>(WorldStatus::Low);
    transfer.host = "127.0.0.1";
    transfer.port = 9110;
    transfer.userId = PackLoginUserId("127.0.0.1");
    for (std::size_t i = 0; i < transfer.validation.size(); ++i) {
        transfer.validation[i] = static_cast<Byte>(i + 1U);
    }
    return transfer;
}

void TestRetailGameTimeHandshakeAfterLoginWorldAck() {
    std::vector<ByteVector> writes;
    LoginWorldNetFrameWork framework(MakeTransfer(), [&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    framework.OnConnected();
    constexpr std::uint16_t seed = 211;
    XorCipher verifier(seed);

    framework.ProcessNetMsg(ServerFrame(
        kSeedAck.wire,
        ByteVector{static_cast<Byte>(seed & 0xFFU), static_cast<Byte>(seed >> 8U)}));
    CHECK(writes.size() == 1);
    CHECK(DecodeClientFrame(writes[0], verifier).opcode == kLoginWorldRequest.wire);

    framework.ProcessNetMsg(ServerFrame(
        kLoginWorldAck.wire,
        ByteVector{0x34, 0x12, 0x00}));

    CHECK(framework.state() == LoginWorldState::AwaitingGameTimeAck);
    CHECK(writes.size() == 2);
    auto request = DecodeClientFrame(writes[1], verifier);
    CHECK(request.opcode == kGameTimeRequest.wire);
    CHECK(request.payload.empty());

    framework.ProcessNetMsg(ServerFrame(kGameTimeAck.wire, ByteVector{20, 25, 17}));
    CHECK(framework.state() == LoginWorldState::CharacterSelect);
    CHECK(framework.gameTime().has_value());
    CHECK(framework.gameTime()->hour == 20);
    CHECK(framework.gameTime()->minute == 25);
    CHECK(framework.gameTime()->second == 17);
}

void TestMalformedGameTimeAckFails() {
    std::vector<ByteVector> writes;
    LoginWorldNetFrameWork framework(MakeTransfer(), [&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    framework.OnConnected();
    framework.ProcessNetMsg(ServerFrame(kSeedAck.wire, ByteVector{7, 0}));
    framework.ProcessNetMsg(ServerFrame(kLoginWorldAck.wire, ByteVector{1, 0, 0}));
    CHECK(framework.state() == LoginWorldState::AwaitingGameTimeAck);

    framework.ProcessNetMsg(ServerFrame(kGameTimeAck.wire, ByteVector{12, 34}));
    CHECK(framework.state() == LoginWorldState::Failed);
    CHECK(!framework.error().empty());
}

} // namespace

int main() {
    TestRetailGameTimeHandshakeAfterLoginWorldAck();
    TestMalformedGameTimeAckFails();
    std::cout << "LOGIN_WORLD_GAMETIME_TESTS=PASS\n";
    return 0;
}
