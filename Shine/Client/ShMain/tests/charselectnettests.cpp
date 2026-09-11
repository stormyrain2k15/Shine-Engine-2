#include "charselectframework.h"
#include "loginworldnetframework.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/XorCipher.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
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

ByteVector ZoneEndpoint(const std::string& host, std::uint16_t port) {
    CHECK(host.size() <= 16);
    ByteVector payload;
    payload.insert(payload.end(), host.begin(), host.end());
    payload.insert(payload.end(), 16 - host.size(), 0);
    payload.push_back(static_cast<Byte>(port & 0xFFU));
    payload.push_back(static_cast<Byte>((port >> 8U) & 0xFFU));
    return payload;
}

std::vector<ClientAvatarInfo> MakeRoster() {
    ClientAvatarInfo avatar;
    avatar.charNo = 42;
    avatar.name = "Observer";
    avatar.level = 17;
    avatar.slot = 2;
    avatar.map = "Rou";
    return {avatar};
}

void TestCharacterSelectionContinuesWorldCipher() {
    std::vector<ByteVector> writes;
    auto worldNet = std::make_shared<Net>([&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    constexpr std::uint16_t seed = 91;
    CHECK(worldNet->SetXorPosition(seed));
    CHECK(worldNet->SendFrame(kLoginWorldRequest.wire, ByteVector(82, 0x11)));

    XorCipher verifier(seed);
    auto loginWorld = DecodeClientFrame(writes[0], verifier);
    CHECK(loginWorld.opcode == kLoginWorldRequest.wire);

    CharSelectFrameWork charSelect(worldNet, 0x1234, MakeRoster());
    CHECK(charSelect.state() == CharSelectState::Ready);
    CHECK(charSelect.SelectSlot(2));
    CHECK(charSelect.state() == CharSelectState::AwaitingLoginAck);
    CHECK(writes.size() == 2);
    CHECK(writes[1][0] == 3);

    auto request = DecodeClientFrame(writes[1], verifier);
    CHECK(request.opcode == kCharacterLoginRequest.wire);
    CHECK(request.payload == ByteVector({2}));

    charSelect.ProcessNetMsg(ServerFrame(
        kCharacterLoginAck.wire,
        ZoneEndpoint("127.0.0.1", 9210)));

    CHECK(charSelect.state() == CharSelectState::ZoneTransferReady);
    CHECK(charSelect.zoneTransfer().has_value());
    CHECK(charSelect.zoneTransfer()->host == "127.0.0.1");
    CHECK(charSelect.zoneTransfer()->port == 9210);
    CHECK(charSelect.zoneTransfer()->slot == 2);
    CHECK(charSelect.zoneTransfer()->charNo == 42);
    CHECK(charSelect.zoneTransfer()->worldManagerHandle == 0x1234);
    CHECK(charSelect.zoneTransfer()->characterId == "Observer");
}

void TestUnknownSlotDoesNotTransmit() {
    std::vector<ByteVector> writes;
    auto worldNet = std::make_shared<Net>([&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });
    CHECK(worldNet->SetXorPosition(3));

    CharSelectFrameWork charSelect(worldNet, 7, MakeRoster());
    CHECK(!charSelect.SelectSlot(4));
    CHECK(charSelect.state() == CharSelectState::Failed);
    CHECK(writes.empty());
}

void TestCharacterLoginFailureIsPreserved() {
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    CHECK(worldNet->SetXorPosition(8));

    CharSelectFrameWork charSelect(worldNet, 7, MakeRoster());
    CHECK(charSelect.SelectSlot(2));

    charSelect.ProcessNetMsg(ServerFrame(
        kCharacterLoginFailAck.wire,
        ByteVector{0x34, 0x12}));
    CHECK(charSelect.state() == CharSelectState::Failed);
    CHECK(charSelect.loginError() == 0x1234);
    CHECK(!charSelect.error().empty());
}

} // namespace

int main() {
    TestCharacterSelectionContinuesWorldCipher();
    TestUnknownSlotDoesNotTransmit();
    TestCharacterLoginFailureIsPreserved();
    std::cout << "CHARSELECT_NET_TESTS=PASS\n";
    return 0;
}
