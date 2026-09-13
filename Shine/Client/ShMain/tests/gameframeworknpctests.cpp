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
    return ack;
}

void PutU16(ByteVector& bytes, std::size_t offset, std::uint16_t value) {
    bytes[offset] = static_cast<Shine::Byte>(value & 0xFFU);
    bytes[offset + 1U] = static_cast<Shine::Byte>((value >> 8U) & 0xFFU);
}

ByteVector MakePopulationPayload(std::uint16_t handle) {
    ByteVector payload(1U + kBriefInfoRegenMobSize, 0U);
    payload[0] = 1U;
    PutU16(payload, 1U, handle);
    PutU16(payload, 4U, 0x4567U);
    return payload;
}

void TestNpcClickAndMenuAckStayOnZoneCipherStream() {
    std::vector<ByteVector> zoneWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    constexpr std::uint16_t zoneSeed = 41U;
    CHECK(zoneNet->SetXorPosition(zoneSeed));

    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
    game.ProcessZoneNetMsg(ServerFrame(kBriefInfoMob.wire, MakePopulationPayload(0x1234U)));
    CHECK(game.visibleMobs().size() == 1U);

    CHECK(game.RequestNpcClick(0x1234U));
    CHECK(zoneWrites.size() == 1U);

    XorCipher verifier(zoneSeed);
    const auto click = DecodeClientFrame(zoneWrites[0], verifier);
    CHECK(click.opcode == kNpcClick.wire);
    CHECK(click.payload == ByteVector({0x34U, 0x12U}));

    game.ProcessZoneNetMsg(ServerFrame(kNpcMenuOpen.wire, ByteVector{0x34U, 0x12U}));
    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.npcMenuHandle().has_value());
    CHECK(*game.npcMenuHandle() == 0x1234U);
    CHECK(zoneWrites.size() == 2U);

    const auto ack = DecodeClientFrame(zoneWrites[1], verifier);
    CHECK(ack.opcode == kNpcMenuOpenAck.wire);
    CHECK(ack.payload == ByteVector({1U}));
}

void TestNpcEndOfTradeUsesEmptyZoneFrame() {
    std::vector<ByteVector> zoneWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    constexpr std::uint16_t zoneSeed = 59U;
    CHECK(zoneNet->SetXorPosition(zoneSeed));
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    CHECK(game.RequestNpcEndOfTrade());
    CHECK(zoneWrites.size() == 1U);

    XorCipher verifier(zoneSeed);
    const auto endTrade = DecodeClientFrame(zoneWrites.front(), verifier);
    CHECK(endTrade.opcode == kNpcEndOfTrade.wire);
    CHECK(endTrade.payload.empty());
}

void TestNpcClickRejectsUnknownHandleAndMalformedMenuOpen() {
    std::vector<ByteVector> zoneWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(kBriefInfoMob.wire, MakePopulationPayload(0x1234U)));
    CHECK(!game.RequestNpcClick(0x5678U));
    CHECK(zoneWrites.empty());

    game.ProcessZoneNetMsg(ServerFrame(kNpcMenuOpen.wire, ByteVector{0x34U}));
    CHECK(game.state() == GameFrameWorkState::Failed);
    CHECK(!game.error().empty());
}

} // namespace

int main() {
    TestNpcClickAndMenuAckStayOnZoneCipherStream();
    TestNpcEndOfTradeUsesEmptyZoneFrame();
    TestNpcClickRejectsUnknownHandleAndMalformedMenuOpen();
    std::cout << "GAME_FRAMEWORK_NPC_TESTS=PASS\n";
    return 0;
}
