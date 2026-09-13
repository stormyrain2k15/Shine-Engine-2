#include "GameFrameWork.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/XorCipher.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <utility>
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
    return ack;
}

void AppendU16(ByteVector& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<Shine::Byte>(value & 0xFFU));
    bytes.push_back(static_cast<Shine::Byte>((value >> 8U) & 0xFFU));
}

void AppendU32(ByteVector& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<Shine::Byte>(value & 0xFFU));
    bytes.push_back(static_cast<Shine::Byte>((value >> 8U) & 0xFFU));
    bytes.push_back(static_cast<Shine::Byte>((value >> 16U) & 0xFFU));
    bytes.push_back(static_cast<Shine::Byte>((value >> 24U) & 0xFFU));
}

void TestSendsCapturedSkillCastRequests() {
    std::vector<ByteVector> zoneWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    constexpr std::uint16_t zoneSeed = 119U;
    CHECK(zoneNet->SetXorPosition(zoneSeed));
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    CHECK(game.RequestSkillObjectCast(0x0C77U, 0x5024U));
    CHECK(game.RequestSkillFieldCast(0x1234U, 0x11223344U, 0x55667788U));
    CHECK(zoneWrites.size() == 2U);

    XorCipher verifier(zoneSeed);

    const auto objectCast = DecodeClientFrame(zoneWrites[0], verifier);
    CHECK(objectCast.opcode == kBattleSkillObjectCastRequest.wire);
    CHECK(objectCast.payload == ByteVector({0x77U, 0x0CU, 0x24U, 0x50U}));

    const auto fieldCast = DecodeClientFrame(zoneWrites[1], verifier);
    CHECK(fieldCast.opcode == kBattleSkillFieldCastRequest.wire);
    CHECK(fieldCast.payload == ByteVector({
        0x34U, 0x12U,
        0x44U, 0x33U, 0x22U, 0x11U,
        0x88U, 0x77U, 0x66U, 0x55U,
    }));
}

void TestDecodesSkillStreamEvents() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(kBattleSkillCastSuccessAck.wire));
    CHECK(game.skillCastSuccessCount() == 1U);

    ByteVector objectStart;
    AppendU16(objectStart, 0x0C77U);
    AppendU16(objectStart, 0x5024U);
    AppendU16(objectStart, 0x0037U);
    game.ProcessZoneNetMsg(ServerFrame(kBattleSkillObjectHitStart.wire, objectStart));

    CHECK(game.skillObjectHitStarts().size() == 1U);
    CHECK(game.skillObjectHitStarts()[0].skillId == 0x0C77U);
    CHECK(game.skillObjectHitStarts()[0].targetHandle == 0x5024U);
    CHECK(game.skillObjectHitStarts()[0].attackSequence == 0x0037U);

    ByteVector fieldStart;
    AppendU16(fieldStart, 0x1234U);
    AppendU32(fieldStart, 0x11223344U);
    AppendU32(fieldStart, 0x55667788U);
    AppendU16(fieldStart, 0x0042U);
    game.ProcessZoneNetMsg(ServerFrame(kBattleSkillFieldHitStart.wire, fieldStart));

    CHECK(game.skillFieldHitStarts().size() == 1U);
    CHECK(game.skillFieldHitStarts()[0].skillId == 0x1234U);
    CHECK(game.skillFieldHitStarts()[0].x == 0x11223344U);
    CHECK(game.skillFieldHitStarts()[0].y == 0x55667788U);
    CHECK(game.skillFieldHitStarts()[0].attackSequence == 0x0042U);

    ByteVector cooldown;
    AppendU16(cooldown, 0x0C77U);
    AppendU32(cooldown, 2500U);
    game.ProcessZoneNetMsg(ServerFrame(kSkillCooldown.wire, cooldown));

    CHECK(game.skillCooldowns().size() == 1U);
    CHECK(game.skillCooldowns()[0].skillId == 0x0C77U);
    CHECK(game.skillCooldowns()[0].cooldownValue == 2500U);
    CHECK(game.state() == GameFrameWorkState::Active);
}

void TestRejectsMalformedSkillStreamEvents() {
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kBattleSkillCastSuccessAck.wire, ByteVector{0U}));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kBattleSkillObjectHitStart.wire, ByteVector(5U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kBattleSkillFieldHitStart.wire, ByteVector(11U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kSkillCooldown.wire, ByteVector(5U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }
}

} // namespace

int main() {
    TestSendsCapturedSkillCastRequests();
    TestDecodesSkillStreamEvents();
    TestRejectsMalformedSkillStreamEvents();
    std::cout << "GAME_FRAMEWORK_SKILL_TESTS=PASS\n";
    return 0;
}
