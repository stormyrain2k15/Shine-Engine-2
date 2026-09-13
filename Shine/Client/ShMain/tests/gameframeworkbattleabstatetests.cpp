#include "GameFrameWork.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"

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

void TestDecodesBattleAbStateSetResetAndInform() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    ByteVector set;
    AppendU16(set, 0x1234U);
    AppendU32(set, 0x0248U);
    game.ProcessZoneNetMsg(ServerFrame(kBattleAbStateSet.wire, set));

    ByteVector reset;
    AppendU16(reset, 0x1234U);
    AppendU32(reset, 0x0248U);
    game.ProcessZoneNetMsg(ServerFrame(kBattleAbStateReset.wire, reset));

    ByteVector inform;
    AppendU32(inform, 0x0311U);
    AppendU32(inform, 15000U);
    game.ProcessZoneNetMsg(ServerFrame(kBattleAbStateInform.wire, inform));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.battleAbStateChanges().size() == 2U);
    CHECK(game.battleAbStateChanges()[0].kind == ClientBattleAbStateChangeKind::Set);
    CHECK(game.battleAbStateChanges()[0].handle == 0x1234U);
    CHECK(game.battleAbStateChanges()[0].stateId == 0x0248U);
    CHECK(game.battleAbStateChanges()[1].kind == ClientBattleAbStateChangeKind::Reset);
    CHECK(game.battleAbStateChanges()[1].handle == 0x1234U);
    CHECK(game.battleAbStateChanges()[1].stateId == 0x0248U);

    CHECK(game.battleAbStateInforms().size() == 1U);
    CHECK(game.battleAbStateInforms()[0].stateId == 0x0311U);
    CHECK(game.battleAbStateInforms()[0].keepMillis == 15000U);
}

void TestRejectsMalformedBattleAbStateFrames() {
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kBattleAbStateSet.wire, ByteVector(5U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kBattleAbStateReset.wire, ByteVector(7U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kBattleAbStateInform.wire, ByteVector(7U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }
}

} // namespace

int main() {
    TestDecodesBattleAbStateSetResetAndInform();
    TestRejectsMalformedBattleAbStateFrames();
    std::cout << "GAME_FRAMEWORK_BATTLE_ABSTATE_TESTS=PASS\n";
    return 0;
}
