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

void AppendInfo(
    ByteVector& bytes,
    std::uint32_t stateId,
    std::uint32_t remainingMillis,
    std::uint32_t strength) {
    AppendU32(bytes, stateId);
    AppendU32(bytes, remainingMillis);
    AppendU32(bytes, strength);
}

void TestDecodesSingleAndListAbStateUpdates() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    ByteVector single;
    AppendU16(single, 0x1234U);
    AppendInfo(single, 0x0248U, 15000U, 7U);
    game.ProcessZoneNetMsg(ServerFrame(kBriefInfoAbStateChange.wire, single));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.abStateUpdates().size() == 1U);
    CHECK(game.abStateUpdates()[0].handle == 0x1234U);
    CHECK(game.abStateUpdates()[0].info.stateId == 0x0248U);
    CHECK(game.abStateUpdates()[0].info.remainingMillis == 15000U);
    CHECK(game.abStateUpdates()[0].info.strength == 7U);

    ByteVector list;
    AppendU16(list, 0x00AAU);
    list.push_back(2U);
    AppendInfo(list, 0x10U, 1000U, 2U);
    AppendInfo(list, 0x20U, 2000U, 4U);
    game.ProcessZoneNetMsg(ServerFrame(kBriefInfoAbStateChangeList.wire, list));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.abStateUpdates().size() == 3U);
    CHECK(game.abStateUpdates()[1].handle == 0x00AAU);
    CHECK(game.abStateUpdates()[1].info.stateId == 0x10U);
    CHECK(game.abStateUpdates()[2].handle == 0x00AAU);
    CHECK(game.abStateUpdates()[2].info.stateId == 0x20U);
    CHECK(game.abStateUpdates()[2].info.remainingMillis == 2000U);
    CHECK(game.abStateUpdates()[2].info.strength == 4U);
}

void TestRejectsMalformedAbStateUpdates() {
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kBriefInfoAbStateChange.wire, ByteVector(13U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        ByteVector list{0x34U, 0x12U, 2U};
        AppendInfo(list, 0x10U, 1000U, 2U);
        game.ProcessZoneNetMsg(ServerFrame(kBriefInfoAbStateChangeList.wire, list));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }
}

} // namespace

int main() {
    TestDecodesSingleAndListAbStateUpdates();
    TestRejectsMalformedAbStateUpdates();
    std::cout << "GAME_FRAMEWORK_ABSTATE_TESTS=PASS\n";
    return 0;
}
