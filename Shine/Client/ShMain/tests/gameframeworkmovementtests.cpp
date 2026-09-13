#include "GameFrameWork.h"

#include "Protocol/FrameCodec.h"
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

constexpr std::uint16_t kChangeModeRequestWire = 0x2008U;
constexpr std::uint16_t kSomeoneChangeModeWire = 0x2009U;
constexpr std::uint16_t kStopRequestWire = 0x2012U;
constexpr std::uint16_t kSomeoneStopWire = 0x2013U;
constexpr std::uint16_t kSomeoneMoveWalkWire = 0x2018U;
constexpr std::uint16_t kSomeoneMoveRunWire = 0x201AU;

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

ByteVector StopRequestPayload(std::uint32_t x, std::uint32_t y) {
    ByteVector payload;
    AppendU32(payload, x);
    AppendU32(payload, y);
    CHECK(payload.size() == 8U);
    return payload;
}

ByteVector StopPayload(std::uint16_t handle, std::uint32_t x, std::uint32_t y) {
    ByteVector payload;
    AppendU16(payload, handle);
    AppendU32(payload, x);
    AppendU32(payload, y);
    CHECK(payload.size() == 10U);
    return payload;
}

ByteVector ModePayload(std::uint16_t handle, Shine::Byte mode) {
    ByteVector payload;
    AppendU16(payload, handle);
    payload.push_back(mode);
    CHECK(payload.size() == 3U);
    return payload;
}

ByteVector MovementPayload(
    std::uint16_t handle,
    std::uint32_t fromX,
    std::uint32_t fromY,
    std::uint32_t toX,
    std::uint32_t toY,
    std::uint16_t speed,
    Shine::Byte moveAttr) {
    ByteVector payload;
    AppendU16(payload, handle);
    AppendU32(payload, fromX);
    AppendU32(payload, fromY);
    AppendU32(payload, toX);
    AppendU32(payload, toY);
    AppendU16(payload, speed);
    payload.push_back(moveAttr);
    CHECK(payload.size() == 21U);
    return payload;
}

ByteVector MovementRequestPayload(
    std::uint32_t fromX,
    std::uint32_t fromY,
    std::uint32_t toX,
    std::uint32_t toY,
    Shine::Byte moveAttr) {
    ByteVector payload;
    AppendU32(payload, fromX);
    AppendU32(payload, fromY);
    AppendU32(payload, toX);
    AppendU32(payload, toY);
    payload.push_back(moveAttr);
    CHECK(payload.size() == 17U);
    return payload;
}

void TestSendsTw2012ChangeModeRequest() {
    std::vector<ByteVector> zoneWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    constexpr std::uint16_t zoneSeed = 29U;
    CHECK(zoneNet->SetXorPosition(zoneSeed));
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    CHECK(game.RequestChangeMode(0x7BU));
    CHECK(zoneWrites.size() == 1U);

    XorCipher verifier(zoneSeed);
    const auto changeMode = DecodeClientFrame(zoneWrites.front(), verifier);
    CHECK(changeMode.opcode == kChangeModeRequestWire);
    CHECK(changeMode.payload == ByteVector({0x7BU}));
}

void TestSendsTw2012StopRequest() {
    std::vector<ByteVector> zoneWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    constexpr std::uint16_t zoneSeed = 37U;
    CHECK(zoneNet->SetXorPosition(zoneSeed));
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    CHECK(game.RequestStop(0x11223344U, 0x55667788U));
    CHECK(zoneWrites.size() == 1U);

    XorCipher verifier(zoneSeed);
    const auto stop = DecodeClientFrame(zoneWrites.front(), verifier);
    CHECK(stop.opcode == kStopRequestWire);
    CHECK(stop.payload == StopRequestPayload(0x11223344U, 0x55667788U));
}

void TestSendsTw2012MovementRequests() {
    std::vector<ByteVector> zoneWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    constexpr std::uint16_t zoneSeed = 91U;
    CHECK(zoneNet->SetXorPosition(zoneSeed));
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    CHECK(game.RequestMoveWalk(
        0x11223344U,
        0x55667788U,
        0x99AABBCCU,
        0xDDEEFF00U,
        0x01U));
    CHECK(game.RequestMoveRun(
        0x01020304U,
        0x11121314U,
        0x21222324U,
        0x31323334U,
        0x80U));
    CHECK(zoneWrites.size() == 2U);

    XorCipher verifier(zoneSeed);
    const auto walk = DecodeClientFrame(zoneWrites[0], verifier);
    CHECK(walk.opcode == kMoveWalkRequest.wire);
    CHECK(walk.payload == MovementRequestPayload(
        0x11223344U,
        0x55667788U,
        0x99AABBCCU,
        0xDDEEFF00U,
        0x01U));

    const auto run = DecodeClientFrame(zoneWrites[1], verifier);
    CHECK(run.opcode == kMoveRunRequest.wire);
    CHECK(run.payload == MovementRequestPayload(
        0x01020304U,
        0x11121314U,
        0x21222324U,
        0x31323334U,
        0x80U));
}

void TestDecodesTw2012ChangeModeStream() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(
        kSomeoneChangeModeWire,
        ModePayload(0x4321U, 0x7BU)));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.modeUpdates().size() == 1U);
    const auto& update = game.modeUpdates().front();
    CHECK(update.handle == 0x4321U);
    CHECK(update.mode == 0x7BU);
}

void TestDecodesTw2012StopStream() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(
        kSomeoneStopWire,
        StopPayload(0x1234U, 0x11223344U, 0x55667788U)));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.stopUpdates().size() == 1U);
    const auto& stop = game.stopUpdates().front();
    CHECK(stop.handle == 0x1234U);
    CHECK(stop.x == 0x11223344U);
    CHECK(stop.y == 0x55667788U);
}

void TestDecodesTw2012MovementStream() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(
        kSomeoneMoveWalkWire,
        MovementPayload(
            0x1234U,
            0x11223344U,
            0x55667788U,
            0x99AABBCCU,
            0xDDEEFF00U,
            0x1357U,
            0x01U)));

    game.ProcessZoneNetMsg(ServerFrame(
        kSomeoneMoveRunWire,
        MovementPayload(
            0x4321U,
            0x01020304U,
            0x11121314U,
            0x21222324U,
            0x31323334U,
            0x2468U,
            0x80U)));

    CHECK(game.movementUpdates().size() == 2U);

    const auto& walk = game.movementUpdates()[0];
    CHECK(walk.kind == ClientMovementKind::Walk);
    CHECK(walk.handle == 0x1234U);
    CHECK(walk.fromX == 0x11223344U);
    CHECK(walk.fromY == 0x55667788U);
    CHECK(walk.toX == 0x99AABBCCU);
    CHECK(walk.toY == 0xDDEEFF00U);
    CHECK(walk.speed == 0x1357U);
    CHECK(walk.moveAttr == 0x01U);

    const auto& run = game.movementUpdates()[1];
    CHECK(run.kind == ClientMovementKind::Run);
    CHECK(run.handle == 0x4321U);
    CHECK(run.fromX == 0x01020304U);
    CHECK(run.fromY == 0x11121314U);
    CHECK(run.toX == 0x21222324U);
    CHECK(run.toY == 0x31323334U);
    CHECK(run.speed == 0x2468U);
    CHECK(run.moveAttr == 0x80U);
    CHECK(game.state() == GameFrameWorkState::Active);
}

void TestRejectsMalformedChangeModeWidths() {
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kSomeoneChangeModeWire, ByteVector(2U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kSomeoneChangeModeWire, ByteVector(4U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }
}

void TestRejectsMalformedStopWidths() {
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kSomeoneStopWire, ByteVector(9U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kSomeoneStopWire, ByteVector(11U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }
}

void TestRejectsNonTwMovementWidths() {
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kSomeoneMoveWalkWire, ByteVector(20U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kSomeoneMoveRunWire, ByteVector(22U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }
}

} // namespace

int main() {
    TestSendsTw2012ChangeModeRequest();
    TestSendsTw2012StopRequest();
    TestSendsTw2012MovementRequests();
    TestDecodesTw2012ChangeModeStream();
    TestDecodesTw2012StopStream();
    TestDecodesTw2012MovementStream();
    TestRejectsMalformedChangeModeWidths();
    TestRejectsMalformedStopWidths();
    TestRejectsNonTwMovementWidths();
    std::cout << "GAME_FRAMEWORK_MOVEMENT_TESTS=PASS\n";
    return 0;
}
