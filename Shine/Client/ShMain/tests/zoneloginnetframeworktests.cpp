#include "zoneloginnetframework.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/ZonePackets.h"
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

ByteVector SeedPayload(std::uint16_t position) {
    return ByteVector{
        static_cast<Byte>(position & 0xFFU),
        static_cast<Byte>((position >> 8U) & 0xFFU),
    };
}

ZoneTransfer MakeTransfer() {
    ZoneTransfer transfer;
    transfer.host = "127.0.0.1";
    transfer.port = 9120;
    transfer.slot = 2;
    transfer.charNo = 42;
    transfer.worldManagerHandle = 0x1234;
    transfer.characterId = "Observer";
    return transfer;
}

ByteVector MakeChecksum() {
    ByteVector checksum(kMapLoginChecksumSize);
    for (std::size_t i = 0; i < checksum.size(); ++i) {
        checksum[i] = static_cast<Byte>(i & 0xFFU);
    }
    return checksum;
}

ByteVector MapLoginAckPayload() {
    ByteVector payload(kMapLoginAckPayloadSize, 0);
    payload[0] = 0x77;
    payload[1] = 0x00;
    for (std::size_t i = 0; i < kMapLoginAckParameterSize; ++i) {
        payload[kMapLoginAckParameterOffset + i] = static_cast<Byte>((i * 3U) & 0xFFU);
    }
    const std::uint32_t x = 123456;
    const std::uint32_t y = 654321;
    payload[kMapLoginAckCoordinateOffset + 0] = static_cast<Byte>(x & 0xFFU);
    payload[kMapLoginAckCoordinateOffset + 1] = static_cast<Byte>((x >> 8U) & 0xFFU);
    payload[kMapLoginAckCoordinateOffset + 2] = static_cast<Byte>((x >> 16U) & 0xFFU);
    payload[kMapLoginAckCoordinateOffset + 3] = static_cast<Byte>((x >> 24U) & 0xFFU);
    payload[kMapLoginAckCoordinateOffset + 4] = static_cast<Byte>(y & 0xFFU);
    payload[kMapLoginAckCoordinateOffset + 5] = static_cast<Byte>((y >> 8U) & 0xFFU);
    payload[kMapLoginAckCoordinateOffset + 6] = static_cast<Byte>((y >> 16U) & 0xFFU);
    payload[kMapLoginAckCoordinateOffset + 7] = static_cast<Byte>((y >> 24U) & 0xFFU);
    return payload;
}

void TestProactiveSeedSendsExactMapLogin() {
    const auto transfer = MakeTransfer();
    const auto checksum = MakeChecksum();
    std::vector<ByteVector> writes;

    ZoneLoginNetFrameWork zoneLogin(transfer, checksum, [&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    zoneLogin.OnConnected();
    CHECK(zoneLogin.state() == ZoneLoginState::AwaitingSeed);

    constexpr std::uint16_t seed = 255;
    XorCipher verifier(seed);
    zoneLogin.ProcessNetMsg(ServerFrame(kSeedAck.wire, SeedPayload(seed)));

    CHECK(zoneLogin.state() == ZoneLoginState::AwaitingMapLoginAck);
    CHECK(writes.size() == 1);
    CHECK(writes[0].size() == 3 + kMapLoginRequestPayloadSize + 2);
    CHECK(writes[0][0] == 0);

    auto mapLogin = DecodeClientFrame(writes[0], verifier);
    CHECK(mapLogin.opcode == kMapLoginRequest.wire);
    CHECK(mapLogin.payload.size() == kMapLoginRequestPayloadSize);
    CHECK(mapLogin.payload[0] == 0x34);
    CHECK(mapLogin.payload[1] == 0x12);
    CHECK(std::string(
        reinterpret_cast<const char*>(mapLogin.payload.data() + kMapLoginCharacterIdOffset),
        transfer.characterId.size()) == transfer.characterId);
    for (std::size_t i = 0; i < checksum.size(); ++i) {
        CHECK(mapLogin.payload[kMapLoginChecksumOffset + i] == checksum[i]);
    }
}

void TestMapLoginAckSendsRetailCompleteCommand() {
    const auto transfer = MakeTransfer();
    std::vector<ByteVector> writes;
    ZoneLoginNetFrameWork zoneLogin(transfer, MakeChecksum(), [&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    constexpr std::uint16_t seed = 7;
    XorCipher verifier(seed);
    zoneLogin.OnConnected();
    zoneLogin.ProcessNetMsg(ServerFrame(kSeedAck.wire, SeedPayload(seed)));
    CHECK(zoneLogin.state() == ZoneLoginState::AwaitingMapLoginAck);
    CHECK(writes.size() == 1);

    auto mapLogin = DecodeClientFrame(writes[0], verifier);
    CHECK(mapLogin.opcode == kMapLoginRequest.wire);

    zoneLogin.ProcessNetMsg(ServerFrame(kMapLoginAck.wire, MapLoginAckPayload()));
    CHECK(zoneLogin.state() == ZoneLoginState::MapLoginCompleteSent);
    CHECK(zoneLogin.mapLogin().has_value());
    CHECK(zoneLogin.mapLogin()->characterHandle == 0x77);
    CHECK(zoneLogin.mapLogin()->parameterData.size() == kMapLoginAckParameterSize);
    CHECK(zoneLogin.mapLogin()->x == 123456U);
    CHECK(zoneLogin.mapLogin()->y == 654321U);
    CHECK(writes.size() == 2);
    CHECK(writes[1][0] == 34); // opcode(2) + retail 32-byte MAP_LOGINCOMPLETE payload

    auto complete = DecodeClientFrame(writes[1], verifier);
    CHECK(complete.opcode == kMapLoginComplete.wire);
    CHECK(complete.payload == ByteVector(32, 0));
}

void TestMapLoginFailureCapturesWrongDataFileIndex() {
    std::vector<ByteVector> writes;
    ZoneLoginNetFrameWork zoneLogin(MakeTransfer(), MakeChecksum(), [&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    zoneLogin.OnConnected();
    zoneLogin.ProcessNetMsg(ServerFrame(kSeedAck.wire, SeedPayload(13)));
    CHECK(zoneLogin.state() == ZoneLoginState::AwaitingMapLoginAck);

    zoneLogin.ProcessNetMsg(ServerFrame(kMapLoginFailAck.wire, ByteVector{0x47, 0x01, 0x1D}));

    CHECK(zoneLogin.state() == ZoneLoginState::Failed);
    CHECK(zoneLogin.mapLoginError() == 0x0147);
    CHECK(zoneLogin.wrongDataFileIndex().has_value());
    CHECK(*zoneLogin.wrongDataFileIndex() == 0x1D);
    CHECK(!zoneLogin.error().empty());
}

void TestMalformedMapLoginFailureFailsWithoutIndex() {
    ZoneLoginNetFrameWork zoneLogin(MakeTransfer(), MakeChecksum(), [](ByteView) {});

    zoneLogin.OnConnected();
    zoneLogin.ProcessNetMsg(ServerFrame(kSeedAck.wire, SeedPayload(14)));
    CHECK(zoneLogin.state() == ZoneLoginState::AwaitingMapLoginAck);

    zoneLogin.ProcessNetMsg(ServerFrame(kMapLoginFailAck.wire, ByteVector{0x47, 0x01}));

    CHECK(zoneLogin.state() == ZoneLoginState::Failed);
    CHECK(!zoneLogin.wrongDataFileIndex().has_value());
    CHECK(!zoneLogin.error().empty());
}

void TestWrongChecksumSizeFailsWithoutTransmit() {
    std::vector<ByteVector> writes;
    ZoneLoginNetFrameWork zoneLogin(MakeTransfer(), ByteVector(959, 0), [&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    zoneLogin.OnConnected();
    CHECK(zoneLogin.state() == ZoneLoginState::Failed);
    CHECK(!zoneLogin.error().empty());
    CHECK(writes.empty());
}

} // namespace

int main() {
    TestProactiveSeedSendsExactMapLogin();
    TestMapLoginAckSendsRetailCompleteCommand();
    TestMapLoginFailureCapturesWrongDataFileIndex();
    TestMalformedMapLoginFailureFailsWithoutIndex();
    TestWrongChecksumSizeFailsWithoutTransmit();
    std::cout << "ZONE_LOGIN_NET_FRAMEWORK_TESTS=PASS\n";
    return 0;
}
