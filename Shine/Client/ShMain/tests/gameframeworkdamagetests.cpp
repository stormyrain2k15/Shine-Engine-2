#include "GameFrameWork.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <utility>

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

ByteVector MakeDamagePayload() {
    constexpr std::size_t targetSize = 14U;
    ByteVector payload(5U + 2U * targetSize, 0U);
    PutU16(payload, 0U, 0x3344U);
    PutU16(payload, 2U, 0x1122U);
    payload[4U] = 2U;

    std::size_t base = 5U;
    PutU16(payload, base + 0U, 0x1234U);
    payload[base + 2U] = 0xA5U;
    payload[base + 3U] = 0x02U;
    PutU32(payload, base + 4U, 500U);
    PutU32(payload, base + 8U, 1500U);
    PutU16(payload, base + 12U, 7U);

    base += targetSize;
    PutU16(payload, base + 0U, 0x5678U);
    payload[base + 2U] = 0x40U;
    payload[base + 3U] = 0x01U;
    PutU32(payload, base + 4U, 250U);
    PutU32(payload, base + 8U, 0U);
    PutU16(payload, base + 12U, 8U);
    return payload;
}

void TestDecodesSkillDamageTargets() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(kBattleSkillHitDamage.wire, MakeDamagePayload()));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.skillDamageEvents().size() == 1U);

    const auto& event = game.skillDamageEvents().front();
    CHECK(event.index == 0x3344U);
    CHECK(event.casterHandle == 0x1122U);
    CHECK(event.targets.size() == 2U);

    CHECK(event.targets[0].handle == 0x1234U);
    CHECK(event.targets[0].flags[0] == 0xA5U);
    CHECK(event.targets[0].flags[1] == 0x02U);
    CHECK(event.targets[0].hpChange == 500U);
    CHECK(event.targets[0].restHp == 1500U);
    CHECK(event.targets[0].hpChangeOrder == 7U);

    CHECK(event.targets[1].handle == 0x5678U);
    CHECK(event.targets[1].flags[0] == 0x40U);
    CHECK(event.targets[1].flags[1] == 0x01U);
    CHECK(event.targets[1].hpChange == 250U);
    CHECK(event.targets[1].restHp == 0U);
    CHECK(event.targets[1].hpChangeOrder == 8U);
}

void TestRejectsMalformedSkillDamageCount() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    auto malformed = MakeDamagePayload();
    malformed[4U] = 3U;
    game.ProcessZoneNetMsg(ServerFrame(kBattleSkillHitDamage.wire, std::move(malformed)));

    CHECK(game.state() == GameFrameWorkState::Failed);
    CHECK(!game.error().empty());
    CHECK(game.skillDamageEvents().empty());
}

} // namespace

int main() {
    TestDecodesSkillDamageTargets();
    TestRejectsMalformedSkillDamageCount();
    std::cout << "GAME_FRAMEWORK_DAMAGE_TESTS=PASS\n";
    return 0;
}
