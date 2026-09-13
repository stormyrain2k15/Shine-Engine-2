#include "GameFrameWork.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/BriefInfoPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/XorCipher.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

namespace {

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

MapLoginAck MakeMapLogin() {
    MapLoginAck ack;
    ack.characterHandle = 0x77U;
    ack.x = 100U;
    ack.y = 200U;
    return ack;
}

void PutU16(ByteVector& bytes, std::size_t offset, std::uint16_t value) {
    bytes[offset] = static_cast<Shine::Byte>(value & 0xFFU);
    bytes[offset + 1U] = static_cast<Shine::Byte>((value >> 8U) & 0xFFU);
}

void PutU32(ByteVector& bytes, std::size_t offset, std::uint32_t value) {
    bytes[offset] = static_cast<Shine::Byte>(value & 0xFFU);
    bytes[offset + 1U] = static_cast<Shine::Byte>((value >> 8U) & 0xFFU);
    bytes[offset + 2U] = static_cast<Shine::Byte>((value >> 16U) & 0xFFU);
    bytes[offset + 3U] = static_cast<Shine::Byte>((value >> 24U) & 0xFFU);
}

ByteVector MakePopulationPayload() {
    ByteVector payload(1U + kBriefInfoRegenMobSize, 0U);
    payload[0] = 1U;
    PutU16(payload, 1U, 0x1234U);
    PutU16(payload, 4U, 0x4567U);
    PutU32(payload, 6U, 1000U);
    PutU32(payload, 10U, 2000U);
    return payload;
}

ByteVector MakeTargetInfoPayload() {
    ByteVector payload(22U, 0U);
    payload[0] = 0x5AU;
    PutU16(payload, 1U, 0x1234U);
    PutU32(payload, 3U, 900U);
    PutU32(payload, 7U, 1200U);
    PutU32(payload, 11U, 300U);
    PutU32(payload, 15U, 450U);
    payload[19U] = 0xA5U;
    PutU16(payload, 20U, 0xBEEFU);
    return payload;
}

void TestTargetsVisibleMobAndDecodesTargetInfo() {
    std::vector<ByteVector> zoneWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    constexpr std::uint16_t zoneSeed = 29U;
    CHECK(zoneNet->SetXorPosition(zoneSeed));

    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
    game.ProcessZoneNetMsg(ServerFrame(kBriefInfoMob.wire, MakePopulationPayload()));
    CHECK(game.visibleMobs().size() == 1U);

    CHECK(game.RequestTarget(0x1234U));
    CHECK(zoneWrites.size() == 1U);

    XorCipher verifier(zoneSeed);
    const auto request = DecodeClientFrame(zoneWrites.front(), verifier);
    CHECK(request.opcode == kBattleTargetRequest.wire);
    CHECK(request.payload == ByteVector({0x34U, 0x12U}));
    CHECK(!game.targetInfo().has_value());

    game.ProcessZoneNetMsg(ServerFrame(kBattleTargetInfo.wire, MakeTargetInfoPayload()));
    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.targetInfo().has_value());

    const auto& target = *game.targetInfo();
    CHECK(target.unknown0 == 0x5AU);
    CHECK(target.handle == 0x1234U);
    CHECK(target.currentHp == 900U);
    CHECK(target.maxHp == 1200U);
    CHECK(target.currentSp == 300U);
    CHECK(target.maxSp == 450U);
    CHECK(target.unknown19 == 0xA5U);
    CHECK(target.unknown20 == 0xBEEFU);
}

void TestRejectsMalformedTargetInfo() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(kBattleTargetInfo.wire, ByteVector(21U, 0U)));

    CHECK(game.state() == GameFrameWorkState::Failed);
    CHECK(!game.error().empty());
}

} // namespace

int main() {
    TestTargetsVisibleMobAndDecodesTargetInfo();
    TestRejectsMalformedTargetInfo();
    std::cout << "GAME_FRAMEWORK_TARGET_TESTS=PASS\n";
    return 0;
}
