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

constexpr std::uint16_t kEmoticonRequestWire = 0x2020U;
constexpr std::uint16_t kSomeoneEmoticonWire = 0x2021U;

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

void TestSendsTw2012EmoticonRequest() {
    std::vector<ByteVector> zoneWrites;
    auto zoneNet = std::make_shared<Net>([&](ByteView bytes) {
        zoneWrites.emplace_back(bytes.begin(), bytes.end());
    });
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    constexpr std::uint16_t zoneSeed = 67U;
    CHECK(zoneNet->SetXorPosition(zoneSeed));
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    CHECK(game.RequestEmoticon(0x2AU));
    CHECK(zoneWrites.size() == 1U);

    XorCipher verifier(zoneSeed);
    const auto emoticon = DecodeClientFrame(zoneWrites.front(), verifier);
    CHECK(emoticon.opcode == kEmoticonRequestWire);
    CHECK(emoticon.payload == ByteVector({0x2AU}));
}

void TestDecodesTw2012EmoticonStream() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(
        kSomeoneEmoticonWire,
        ByteVector{0x34U, 0x12U, 0x2AU}));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.emoticonUpdates().size() == 1U);
    const auto& update = game.emoticonUpdates().front();
    CHECK(update.handle == 0x1234U);
    CHECK(update.emoticonId == 0x2AU);
}

void TestRejectsMalformedEmoticonWidths() {
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kSomeoneEmoticonWire, ByteVector(2U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kSomeoneEmoticonWire, ByteVector(4U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }
}

} // namespace

int main() {
    TestSendsTw2012EmoticonRequest();
    TestDecodesTw2012EmoticonStream();
    TestRejectsMalformedEmoticonWidths();
    std::cout << "GAME_FRAMEWORK_EMOTICON_TESTS=PASS\n";
    return 0;
}
