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

void TestSendsEncryptedItemPickRequest() {
    std::vector<ByteVector> zoneWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    constexpr std::uint16_t zoneSeed = 41U;
    CHECK(zoneNet->SetXorPosition(zoneSeed));

    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
    CHECK(!game.RequestItemPick(0U));
    CHECK(!game.RequestItemPick(0xFFFFU));
    CHECK(zoneWrites.empty());

    CHECK(game.RequestItemPick(0x2244U));
    CHECK(zoneWrites.size() == 1U);

    XorCipher verifier(zoneSeed);
    const auto request = DecodeClientFrame(zoneWrites.front(), verifier);
    CHECK(request.opcode == kItemPickRequest.wire);
    CHECK(request.payload == ByteVector({0x44U, 0x22U}));
}

void TestSendsCapturedInventoryRequests() {
    std::vector<ByteVector> zoneWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    constexpr std::uint16_t zoneSeed = 73U;
    CHECK(zoneNet->SetXorPosition(zoneSeed));
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    CHECK(game.RequestItemBuy(0x1234U, 0x11223344U));
    CHECK(game.RequestItemRelocate(0x0102U, 0xA0B0U));
    CHECK(game.RequestItemEquip(0x7AU));
    CHECK(game.RequestItemUse(0x3344U));
    CHECK(zoneWrites.size() == 4U);

    XorCipher verifier(zoneSeed);

    const auto buy = DecodeClientFrame(zoneWrites[0], verifier);
    CHECK(buy.opcode == kItemBuyRequest.wire);
    CHECK(buy.payload == ByteVector({0x34U, 0x12U, 0x44U, 0x33U, 0x22U, 0x11U}));

    const auto relocate = DecodeClientFrame(zoneWrites[1], verifier);
    CHECK(relocate.opcode == kItemRelocateRequest.wire);
    CHECK(relocate.payload == ByteVector({0x02U, 0x01U, 0xB0U, 0xA0U}));

    const auto equip = DecodeClientFrame(zoneWrites[2], verifier);
    CHECK(equip.opcode == kItemEquipRequest.wire);
    CHECK(equip.payload == ByteVector({0x7AU}));

    const auto use = DecodeClientFrame(zoneWrites[3], verifier);
    CHECK(use.opcode == kItemUseRequest.wire);
    CHECK(use.payload == ByteVector({0x44U, 0x33U}));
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
    TestSendsEncryptedItemPickRequest();
    TestSendsCapturedInventoryRequests();
    TestDecodesItemPickAck();
    TestRejectsLegacySizedItemPickAck();
    std::cout << "GAME_FRAMEWORK_ITEM_TESTS=PASS\n";
    return 0;
}
