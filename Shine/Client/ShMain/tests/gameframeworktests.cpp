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

constexpr std::uint16_t kOpaqueZoneTestOpcode = 0x7FFEU;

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

Shine::Protocol::TW2012::MapLoginAck MakeMapLogin() {
    Shine::Protocol::TW2012::MapLoginAck ack;
    ack.characterHandle = 0x77;
    ack.x = 123456;
    ack.y = 654321;
    for (std::size_t i = 0; i < ack.parameterData.size(); ++i) {
        ack.parameterData[i] = static_cast<unsigned char>((i * 3U) & 0xFFU);
    }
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

ByteVector MakeWorldPopulationPayload() {
    ByteVector payload(1U + 2U * kBriefInfoRegenMobSize, 0U);
    payload[0] = 2U;

    const std::size_t first = 1U;
    PutU16(payload, first, 0x1234U);
    payload[first + 2U] = 2U;
    PutU16(payload, first + 3U, 0x4567U);
    PutU32(payload, first + 5U, 0x11223344U);
    PutU32(payload, first + 9U, 0x55667788U);
    payload[first + 13U] = 9U;
    payload[first + 14U] = 3U;
    payload[first + 15U] = 0xA1U;
    payload[first + 91U] = 0xB2U;

    const std::size_t second = 1U + kBriefInfoRegenMobSize;
    PutU16(payload, second, 0x00AAU);
    payload[second + 2U] = 4U;
    PutU16(payload, second + 3U, 0x00BBU);
    PutU32(payload, second + 5U, 321U);
    PutU32(payload, second + 9U, 654U);
    payload[second + 13U] = 12U;
    payload[second + 14U] = 5U;
    return payload;
}

void TestOwnsBothLiveNetworksAndMapState() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    const auto mapLogin = MakeMapLogin();

    GameFrameWork game(zoneNet, worldNet, mapLogin);

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.ZoneNetShared() == zoneNet);
    CHECK(game.WorldMgrNetShared() == worldNet);
    CHECK(game.characterHandle() == mapLogin.characterHandle);
    CHECK(game.x() == mapLogin.x);
    CHECK(game.y() == mapLogin.y);
    CHECK(game.parameterData() == mapLogin.parameterData);
}

void TestZoneAndWorldCipherStreamsRemainIndependent() {
    std::vector<ByteVector> zoneWrites;
    std::vector<ByteVector> worldWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([&](ByteView bytes) {
        worldWrites.emplace_back(bytes.begin(), bytes.end());
    });

    constexpr std::uint16_t zoneSeed = 19;
    constexpr std::uint16_t worldSeed = 233;
    CHECK(zoneNet->SetXorPosition(zoneSeed));
    CHECK(worldNet->SetXorPosition(worldSeed));

    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
    CHECK(game.ZoneNetShared()->SendFrame(kNpcEndOfTrade.wire, {}));
    CHECK(game.WorldMgrNetShared()->SendFrame(
        kCharacterOptionShortcutSizeRequest.wire,
        ByteVector{0x34, 0x12}));

    CHECK(zoneWrites.size() == 1);
    CHECK(worldWrites.size() == 1);
    CHECK(zoneWrites[0][0] == 2);
    CHECK(worldWrites[0][0] == 4);

    XorCipher zoneVerifier(zoneSeed);
    XorCipher worldVerifier(worldSeed);
    const auto zoneFrame = DecodeClientFrame(zoneWrites[0], zoneVerifier);
    const auto worldFrame = DecodeClientFrame(worldWrites[0], worldVerifier);

    CHECK(zoneFrame.opcode == kNpcEndOfTrade.wire);
    CHECK(zoneFrame.payload.empty());
    CHECK(worldFrame.opcode == kCharacterOptionShortcutSizeRequest.wire);
    CHECK(worldFrame.payload == ByteVector({0x34, 0x12}));
}

void TestPostLoginServerFramesDispatchWithoutRendering() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(kOpaqueZoneTestOpcode, ByteVector{1, 2, 3, 4}));
    game.ProcessWorldMgrNetMsg(ServerFrame(
        kCharacterOptionShortcutSizeAck.wire,
        ByteVector{5, 6}));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.zoneFrames().size() == 1);
    CHECK(game.zoneFrames()[0].opcode == kOpaqueZoneTestOpcode);
    CHECK(game.zoneFrames()[0].payload == ByteVector({1, 2, 3, 4}));
    CHECK(game.worldMgrFrames().size() == 1);
    CHECK(game.worldMgrFrames()[0].opcode == kCharacterOptionShortcutSizeAck.wire);
    CHECK(game.worldMgrFrames()[0].payload == ByteVector({5, 6}));
}

void TestFindsFirstWorldPopulationFrameAfterOtherZoneTraffic() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    CHECK(game.firstWorldPopulationFrame() == nullptr);

    game.ProcessZoneNetMsg(ServerFrame(
        kOpaqueZoneTestOpcode,
        ByteVector{0xAA}));
    CHECK(game.firstWorldPopulationFrame() == nullptr);

    const auto populationPayload = MakeWorldPopulationPayload();
    game.ProcessZoneNetMsg(ServerFrame(kBriefInfoMob.wire, populationPayload));

    const auto* population = game.firstWorldPopulationFrame();
    CHECK(population != nullptr);
    CHECK(population->opcode == kBriefInfoMob.wire);
    CHECK(population->payload == populationPayload);
}

void TestDecodesWorldPopulationIntoVisibleMobs() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(kBriefInfoMob.wire, MakeWorldPopulationPayload()));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.visibleMobs().size() == 2U);

    const auto& first = game.visibleMobs()[0];
    CHECK(first.handle == 0x1234U);
    CHECK(first.mode == 2U);
    CHECK(first.mobId == 0x4567U);
    CHECK(first.x == 0x11223344U);
    CHECK(first.y == 0x55667788U);
    CHECK(first.direction == 9U);
    CHECK(first.flagState == 3U);
    CHECK(first.flag[0] == 0xA1U);
    CHECK(first.animation[0] == 0xB2U);

    const auto& second = game.visibleMobs()[1];
    CHECK(second.handle == 0x00AAU);
    CHECK(second.mode == 4U);
    CHECK(second.mobId == 0x00BBU);
    CHECK(second.x == 321U);
    CHECK(second.y == 654U);
    CHECK(second.direction == 12U);
    CHECK(second.flagState == 5U);
}

void TestRejectsMalformedWorldPopulationBatch() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(kBriefInfoMob.wire, ByteVector{2U}));

    CHECK(game.state() == GameFrameWorkState::Failed);
    CHECK(!game.error().empty());
}

void TestAdoptsDeferredWorldManagerBootstrap() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    std::vector<Frame> deferred;
    deferred.push_back(Frame{kCharacterOptionImproveGetShortcutData.wire, ByteVector(44, 0x32)});
    deferred.push_back(Frame{kCharacterOptionImproveGetKeymap.wire, ByteVector(382, 0x33)});
    deferred.push_back(Frame{kCharacterOptionImproveGetGameOption.wire, ByteVector(74, 0x34)});

    GameFrameWork game(zoneNet, worldNet, MakeMapLogin(), std::move(deferred));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.worldMgrFrames().size() == 3);
    CHECK(game.worldMgrFrames()[0].opcode == kCharacterOptionImproveGetShortcutData.wire);
    CHECK(game.worldMgrFrames()[0].payload.size() == 44);
    CHECK(game.worldMgrFrames()[1].opcode == kCharacterOptionImproveGetKeymap.wire);
    CHECK(game.worldMgrFrames()[1].payload.size() == 382);
    CHECK(game.worldMgrFrames()[2].opcode == kCharacterOptionImproveGetGameOption.wire);
    CHECK(game.worldMgrFrames()[2].payload.size() == 74);
}

void TestPostHandoffWorldOptionsAreAckDrivenOnExistingCipherStream() {
    std::vector<ByteVector> worldWrites;
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([&](ByteView bytes) {
        worldWrites.emplace_back(bytes.begin(), bytes.end());
    });

    constexpr std::uint16_t worldSeed = 317;
    CHECK(worldNet->SetXorPosition(worldSeed));

    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
    CHECK(game.RequestPostHandoffWorldOptions());
    CHECK(game.postHandoffWorldOptionsRequested());
    CHECK(!game.postHandoffWorldOptionsComplete());
    CHECK(worldWrites.size() == 1);
    CHECK(worldWrites[0][0] == 2);

    XorCipher verifier(worldSeed);
    const auto shortcut = DecodeClientFrame(worldWrites[0], verifier);
    CHECK(shortcut.opcode == kCharacterOptionShortcutSizeRequest.wire);
    CHECK(shortcut.payload.empty());

    game.ProcessWorldMgrNetMsg(ServerFrame(
        kCharacterOptionShortcutSizeAck.wire,
        ByteVector(25, 0x05)));
    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(worldWrites.size() == 2);
    CHECK(worldWrites[1][0] == 2);
    const auto window = DecodeClientFrame(worldWrites[1], verifier);
    CHECK(window.opcode == kCharacterOptionWindowPositionRequest.wire);
    CHECK(window.payload.empty());

    game.ProcessWorldMgrNetMsg(ServerFrame(
        kCharacterOptionWindowPositionAck.wire,
        ByteVector(393, 0x0D)));
    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(worldWrites.size() == 3);
    CHECK(worldWrites[2][0] == 2);
    const auto auxiliary = DecodeClientFrame(worldWrites[2], verifier);
    CHECK(auxiliary.opcode == kPostHandoffAuxRequest.wire);
    CHECK(auxiliary.payload.empty());

    game.ProcessWorldMgrNetMsg(ServerFrame(
        kPostHandoffAuxAck.wire,
        ByteVector(4, 0x07)));
    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.postHandoffWorldOptionsComplete());
    CHECK(!game.RequestPostHandoffWorldOptions());
    CHECK(worldWrites.size() == 3);
}

void TestMissingNetworkFails() {
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(nullptr, worldNet, MakeMapLogin());
    CHECK(game.state() == GameFrameWorkState::Failed);
    CHECK(!game.error().empty());
}

} // namespace

int main() {
    TestOwnsBothLiveNetworksAndMapState();
    TestZoneAndWorldCipherStreamsRemainIndependent();
    TestPostLoginServerFramesDispatchWithoutRendering();
    TestFindsFirstWorldPopulationFrameAfterOtherZoneTraffic();
    TestDecodesWorldPopulationIntoVisibleMobs();
    TestRejectsMalformedWorldPopulationBatch();
    TestAdoptsDeferredWorldManagerBootstrap();
    TestPostHandoffWorldOptionsAreAckDrivenOnExistingCipherStream();
    TestMissingNetworkFails();
    std::cout << "GAME_FRAMEWORK_TESTS=PASS\n";
    return 0;
}
