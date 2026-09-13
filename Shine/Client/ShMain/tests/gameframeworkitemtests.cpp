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

void TestDecodesItemPickAck() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    ByteVector payload(10U, 0U);
    PutU16(payload, 0U, 0x1234U);
    PutU32(payload, 2U, 0x11223344U);
    PutU16(payload, 6U, 0x0055U);
    PutU16(payload, 8U, 0x6677U);
    game.ProcessZoneNetMsg(ServerFrame(kItemPickAck.wire, std::move(payload)));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.itemPickAcks().size() == 1U);
    const auto& ack = game.itemPickAcks().front();
    CHECK(ack.itemId == 0x1234U);
    CHECK(ack.lot == 0x11223344U);
    CHECK(ack.error == 0x0055U);
    CHECK(ack.itemHandle == 0x6677U);
}

void TestRejectsLegacySizedItemPickAck() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    ByteVector legacyPayload(8U, 0U);
    PutU16(legacyPayload, 0U, 0x1234U);
    PutU32(legacyPayload, 2U, 5U);
    PutU16(legacyPayload, 6U, 0U);
    game.ProcessZoneNetMsg(ServerFrame(kItemPickAck.wire, std::move(legacyPayload)));

    CHECK(game.state() == GameFrameWorkState::Failed);
    CHECK(!game.error().empty());
    CHECK(game.itemPickAcks().empty());
}

} // namespace

int main() {
    TestDecodesItemPickAck();
    TestRejectsLegacySizedItemPickAck();
    std::cout << "GAME_FRAMEWORK_ITEM_TESTS=PASS\n";
    return 0;
}
