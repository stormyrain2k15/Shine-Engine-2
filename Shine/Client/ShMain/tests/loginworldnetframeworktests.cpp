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

void PutU16(ByteVector& out, std::size_t offset, std::uint16_t value) {
    out[offset] = static_cast<Byte>(value & 0xFFU);
    out[offset + 1] = static_cast<Byte>((value >> 8U) & 0xFFU);
}

void PutU32(ByteVector& out, std::size_t offset, std::uint32_t value) {
    out[offset] = static_cast<Byte>(value & 0xFFU);
    out[offset + 1] = static_cast<Byte>((value >> 8U) & 0xFFU);
    out[offset + 2] = static_cast<Byte>((value >> 16U) & 0xFFU);
    out[offset + 3] = static_cast<Byte>((value >> 24U) & 0xFFU);
}

void PutFixed(ByteVector& out, std::size_t offset, std::size_t width, const std::string& value) {
    CHECK(value.size() <= width);
    for (std::size_t i = 0; i < value.size(); ++i) {
        out[offset + i] = static_cast<Byte>(static_cast<unsigned char>(value[i]));
    }
}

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

ByteVector SeedPayload(std::uint16_t position) {
    return ByteVector{
        static_cast<Byte>(position & 0xFFU),
        static_cast<Byte>((position >> 8U) & 0xFFU),
    };
}

WorldTransfer MakeTransfer() {
    WorldTransfer transfer{};
    transfer.status = static_cast<std::uint8_t>(WorldStatus::Low);
    transfer.host = "127.0.0.1";
    transfer.port = 9110;
    transfer.userId = PackLoginUserId("test");
    for (std::size_t i = 0; i < transfer.validation.size(); ++i) {
        transfer.validation[i] = static_cast<Byte>(i + 1U);
    }
    return transfer;
}

ByteVector OneAvatarRoster(std::uint16_t sessionHandle) {
    constexpr std::size_t recordSize = 125;
    ByteVector payload(3 + recordSize, 0);
    PutU16(payload, 0, sessionHandle);
    payload[2] = 1;

    const std::size_t record = 3;
    PutU32(payload, record + 0, 42);
    PutFixed(payload, record + 4, 20, "Observer");
    PutU16(payload, record + 24, 17);
    payload[record + 26] = 2;
    PutFixed(payload, record + 27, 12, "Rou");

    constexpr std::uint8_t race = 1;
    constexpr std::uint8_t classId = 6;
    constexpr std::uint8_t gender = 1;
    payload[record + 44] = static_cast<Byte>(
        (race & 0x03U) | ((classId & 0x1FU) << 2U) | ((gender & 0x01U) << 7U));
    payload[record + 45] = 3;
    payload[record + 46] = 4;
    payload[record + 47] = 5;

    PutFixed(payload, record + 95, 12, "Rou");
    PutU32(payload, record + 107, 100);
    PutU32(payload, record + 111, 200);
    return payload;
}

void TestTransferSeam() {
    const auto transfer = MakeTransfer();
    LoginWorldNetFrameWork framework(transfer);

    CHECK(framework.transfer().status == transfer.status);
    CHECK(framework.transfer().host == transfer.host);
    CHECK(framework.transfer().port == transfer.port);
    CHECK(framework.transfer().userId == transfer.userId);
    CHECK(framework.transfer().validation == transfer.validation);
}

void TestSeedSendsLoginWorldAndParsesRoster() {
    const auto transfer = MakeTransfer();
    std::vector<ByteVector> writes;
    LoginWorldNetFrameWork framework(transfer, [&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    framework.OnConnected();
    CHECK(framework.state() == LoginWorldState::AwaitingSeed);

    constexpr std::uint16_t seed = 177;
    XorCipher verifier(seed);
    framework.ProcessNetMsg(ServerFrame(kSeedAck.wire, SeedPayload(seed)));

    CHECK(framework.state() == LoginWorldState::AwaitingLoginWorldAck);
    CHECK(writes.size() == 1);
    CHECK(writes[0][0] == kLoginWorldPayloadSize + 2);

    auto loginWorld = DecodeClientFrame(writes[0], verifier);
    CHECK(loginWorld.opcode == kLoginWorldRequest.wire);
    CHECK(loginWorld.payload.size() == kLoginWorldPayloadSize);
    for (std::size_t i = 0; i < transfer.userId.size(); ++i) {
        CHECK(loginWorld.payload[i] == transfer.userId[i]);
    }
    for (std::size_t i = 0; i < transfer.validation.size(); ++i) {
        CHECK(loginWorld.payload[kLoginWorldPrefixWidth + i] == transfer.validation[i]);
    }

    constexpr std::uint16_t sessionHandle = 0x1234;
    framework.ProcessNetMsg(ServerFrame(kLoginWorldAck.wire, OneAvatarRoster(sessionHandle)));

    CHECK(framework.state() == LoginWorldState::AwaitingGameTimeAck);
    CHECK(writes.size() == 2);
    auto gameTimeReq = DecodeClientFrame(writes[1], verifier);
    CHECK(gameTimeReq.opcode == kGameTimeRequest.wire);
    CHECK(gameTimeReq.payload.empty());

    framework.ProcessNetMsg(ServerFrame(kGameTimeAck.wire, ByteVector{20, 25, 17}));
    CHECK(framework.state() == LoginWorldState::CharacterSelect);
    CHECK(framework.sessionHandle() == sessionHandle);
    CHECK(framework.avatars().size() == 1);
    CHECK(framework.avatars()[0].charNo == 42);
    CHECK(framework.avatars()[0].name == "Observer");
    CHECK(framework.avatars()[0].level == 17);
    CHECK(framework.avatars()[0].slot == 2);
    CHECK(framework.avatars()[0].map == "Rou");
    CHECK(framework.avatars()[0].race == 1);
    CHECK(framework.avatars()[0].classId == 6);
    CHECK(framework.avatars()[0].gender == 1);
    CHECK(framework.avatars()[0].hair == 3);
    CHECK(framework.avatars()[0].hairColor == 4);
    CHECK(framework.avatars()[0].face == 5);
    CHECK(framework.avatars()[0].loginZone == "Rou");
    CHECK(framework.avatars()[0].x == 100);
    CHECK(framework.avatars()[0].y == 200);
}

void TestWorldManagerNetCarriesCipherPastLoginWorld() {
    const auto transfer = MakeTransfer();
    std::vector<ByteVector> writes;
    LoginWorldNetFrameWork framework(transfer, [&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    framework.OnConnected();
    const auto worldNet = framework.worldMgrNet();
    CHECK(worldNet != nullptr);

    constexpr std::uint16_t seed = 91;
    XorCipher verifier(seed);
    framework.ProcessNetMsg(ServerFrame(kSeedAck.wire, SeedPayload(seed)));
    CHECK(writes.size() == 1);

    auto loginWorld = DecodeClientFrame(writes[0], verifier);
    CHECK(loginWorld.opcode == kLoginWorldRequest.wire);

    CHECK(worldNet->SendFrame(kCharacterLoginRequest.wire, ByteVector{2}));
    CHECK(writes.size() == 2);
    CHECK(writes[1][0] == 3);
    auto charLogin = DecodeClientFrame(writes[1], verifier);
    CHECK(charLogin.opcode == kCharacterLoginRequest.wire);
    CHECK(charLogin.payload == ByteVector({2}));
}

void TestFragmentedSeedFrame() {
    const auto transfer = MakeTransfer();
    std::vector<ByteVector> writes;
    LoginWorldNetFrameWork framework(transfer, [&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    framework.OnConnected();
    auto frame = ServerFrame(kSeedAck.wire, SeedPayload(23));
    CHECK(frame.size() > 2);

    framework.ProcessNetMsg(ByteView(frame.data(), 2));
    CHECK(framework.state() == LoginWorldState::AwaitingSeed);
    CHECK(writes.empty());

    framework.ProcessNetMsg(ByteView(frame.data() + 2, frame.size() - 2));
    CHECK(framework.state() == LoginWorldState::AwaitingLoginWorldAck);
    CHECK(writes.size() == 1);
}

void TestMalformedRosterFails() {
    const auto transfer = MakeTransfer();
    std::vector<ByteVector> writes;
    LoginWorldNetFrameWork framework(transfer, [&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    framework.OnConnected();
    framework.ProcessNetMsg(ServerFrame(kSeedAck.wire, SeedPayload(11)));
    CHECK(framework.state() == LoginWorldState::AwaitingLoginWorldAck);

    ByteVector malformed{0x34, 0x12, 0x02};
    malformed.resize(3 + 125, 0);
    framework.ProcessNetMsg(ServerFrame(kLoginWorldAck.wire, std::move(malformed)));

    CHECK(framework.state() == LoginWorldState::Failed);
    CHECK(!framework.error().empty());
}

} // namespace

int main() {
    TestTransferSeam();
    TestSeedSendsLoginWorldAndParsesRoster();
    TestWorldManagerNetCarriesCipherPastLoginWorld();
    TestFragmentedSeedFrame();
    TestMalformedRosterFails();
    std::cout << "LOGIN_WORLD_NET_FRAMEWORK_TESTS=PASS\n";
    return 0;
}
