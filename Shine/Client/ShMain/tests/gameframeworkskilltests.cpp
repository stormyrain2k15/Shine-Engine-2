#include "GameFrameWork.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>

namespace {

using Shine::ByteVector;
using Shine::ByteView;
using Shine::Protocol::Frame;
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
    TestDecodesSkillStreamEvents();
    TestRejectsMalformedSkillStreamEvents();
    std::cout << "GAME_FRAMEWORK_SKILL_TESTS=PASS\n";
    return 0;
}
