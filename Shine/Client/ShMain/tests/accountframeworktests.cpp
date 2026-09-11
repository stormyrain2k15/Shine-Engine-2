#include "accountframework.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/XorCipher.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

using Shine::Byte;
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

ByteVector AllowedPayload(bool allowed = true) {
    return ByteVector{
        static_cast<Byte>(allowed ? 1 : 0),
        0,
    };
}

ByteVector SeedPayload(std::uint16_t position) {
    return ByteVector{
        static_cast<Byte>(position & 0xFFU),
        static_cast<Byte>((position >> 8U) & 0xFFU),
    };
}

ByteVector RetailVersionPayload() {
    return ByteVector{0xD8, 0x07, 0x01, 0x0A, 0x00};
}

ByteVector RetailXTrapPayload() {
    return ByteVector{
        0x1D,
        '3','3','B','5','4','3','B','0','C','A','6','E','7','C',
        '4','1','E','5','D','1','D','0','6','5','1','3','0','7',
        0x00,
    };
}

void AppendFixed(ByteVector& out, const std::string& value, std::size_t width) {
    out.insert(out.end(), value.begin(), value.end());
    out.insert(out.end(), width - value.size(), 0);
}

ByteVector WorldListPayload() {
    ByteVector payload;
    payload.push_back(2);

    payload.push_back(0);
    AppendFixed(payload, "SweetAlliance", 16);
    payload.push_back(static_cast<Byte>(WorldStatus::Low));

    payload.push_back(1);
    AppendFixed(payload, "TestWorld", 16);
    payload.push_back(static_cast<Byte>(WorldStatus::Maintenance));
    return payload;
}

ByteVector WorldTransferPayload() {
    ByteVector payload;
    payload.push_back(static_cast<Byte>(WorldStatus::Low));
    AppendFixed(payload, "127.0.0.1", 16);
    payload.push_back(0x96);
    payload.push_back(0x23); // 9110 little-endian
    for (std::size_t i = 0; i < kWorldTransferGuidWidth; ++i) {
        payload.push_back(static_cast<Byte>(i));
    }
    return payload;
}

void ReachReadyForLogin(AccountFrameWork& account,
                        std::vector<ByteVector>& writes,
                        std::uint16_t seed,
                        XorCipher& verifier) {
    account.OnConnected();
    CHECK(account.state() == AccountState::AwaitingSeed);

    account.ProcessNetMsg(ServerFrame(kSeedAck.wire, SeedPayload(seed)));
    CHECK(account.state() == AccountState::AwaitingVersionAck);
    CHECK(writes.size() == 1);
    CHECK(writes[0][0] == 7); // opcode(2) + version payload(5), prefix is plaintext

    const auto version = DecodeClientFrame(writes[0], verifier);
    CHECK(version.opcode == kVersionRequest.wire);
    CHECK(version.payload == RetailVersionPayload());

    account.ProcessNetMsg(ServerFrame(kVersionAllowedAck.wire, AllowedPayload()));
    CHECK(account.state() == AccountState::ReadyForLogin);
    CHECK(writes.size() == 1);
}

void ReachWorldSelect(AccountFrameWork& account,
                      std::vector<ByteVector>& writes,
                      XorCipher& verifier) {
    CHECK(account.TryUserLogin("test", "serial", "uid", "sid"));
    CHECK(account.state() == AccountState::AwaitingLoginAck);
    CHECK(writes.size() == 2);
    CHECK(writes[1][0] == 0x66); // opcode(2) + login payload(100)

    const auto login = DecodeClientFrame(writes[1], verifier);
    CHECK(login.opcode == kTwLoginRequest.wire);
    CHECK(login.payload.size() == kLoginPayloadSize);

    account.ProcessNetMsg(ServerFrame(kLoginAck.wire, WorldListPayload()));
    CHECK(account.state() == AccountState::AwaitingXTrapAck);
    CHECK(account.worlds().size() == 2);
    CHECK(writes.size() == 3);
    CHECK(writes[2][0] == 0x20); // opcode(2) + XTrap payload(30)

    const auto xtrap = DecodeClientFrame(writes[2], verifier);
    CHECK(xtrap.opcode == kXTrapRequest.wire);
    CHECK(xtrap.payload == RetailXTrapPayload());

    account.ProcessNetMsg(ServerFrame(kXTrapAck.wire, AllowedPayload()));
    CHECK(account.state() == AccountState::WorldSelect);
}

void TestSeedVersionLoginAndXTrapOrder() {
    std::vector<ByteVector> writes;
    AccountFrameWork account([&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    constexpr std::uint16_t seed = 237;
    XorCipher verifier(seed);
    ReachReadyForLogin(account, writes, seed, verifier);

    CHECK(account.TryUserLogin("test", "serial", "uid", "sid"));
    CHECK(account.state() == AccountState::AwaitingLoginAck);
    CHECK(writes.size() == 2);
    CHECK(writes[1][0] == 0x66);

    const auto login = DecodeClientFrame(writes[1], verifier);
    CHECK(login.opcode == kTwLoginRequest.wire);
    CHECK(login.payload.size() == kLoginPayloadSize);
    CHECK(std::string(reinterpret_cast<const char*>(login.payload.data()), 4) == "test");
    CHECK(login.payload[4] == 0);
    CHECK(std::string(reinterpret_cast<const char*>(login.payload.data() + kUsernameWidth), 6) == "serial");
    CHECK(std::string(reinterpret_cast<const char*>(login.payload.data() + kUsernameWidth + kSerialWidth), 3) == "uid");
    CHECK(std::string(reinterpret_cast<const char*>(login.payload.data() + kUsernameWidth + kSerialWidth + kUidWidth), 3) == "sid");

    account.ProcessNetMsg(ServerFrame(kLoginAck.wire, WorldListPayload()));
    CHECK(account.state() == AccountState::AwaitingXTrapAck);
    CHECK(writes.size() == 3);
    CHECK(writes[2][0] == 0x20);

    const auto xtrap = DecodeClientFrame(writes[2], verifier);
    CHECK(xtrap.opcode == kXTrapRequest.wire);
    CHECK(xtrap.payload == RetailXTrapPayload());

    account.ProcessNetMsg(ServerFrame(kXTrapAck.wire, AllowedPayload()));
    CHECK(account.state() == AccountState::WorldSelect);
}

void TestWorldListAndSelection() {
    std::vector<ByteVector> writes;
    AccountFrameWork account([&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    constexpr std::uint16_t seed = 31;
    XorCipher verifier(seed);
    ReachReadyForLogin(account, writes, seed, verifier);
    ReachWorldSelect(account, writes, verifier);

    CHECK(account.worlds().size() == 2);
    CHECK(account.worlds()[0].id == 0);
    CHECK(account.worlds()[0].name == "SweetAlliance");
    CHECK(account.worlds()[0].status == static_cast<std::uint8_t>(WorldStatus::Low));
    CHECK(account.worlds()[1].id == 1);
    CHECK(account.worlds()[1].name == "TestWorld");

    CHECK(account.NcUserWorldStatusReq());
    CHECK(writes.size() == 4);
    CHECK(writes[3][0] == 2);
    const auto statusRequest = DecodeClientFrame(writes[3], verifier);
    CHECK(statusRequest.opcode == kWorldStatusRequest.wire);
    CHECK(statusRequest.payload.empty());

    ByteVector refreshed;
    refreshed.push_back(1);
    refreshed.push_back(0);
    AppendFixed(refreshed, "SweetAlliance", 16);
    refreshed.push_back(static_cast<Byte>(WorldStatus::Medium));
    account.ProcessNetMsg(ServerFrame(kWorldStatusAck.wire, refreshed));
    CHECK(account.state() == AccountState::WorldSelect);
    CHECK(account.worlds().size() == 1);
    CHECK(account.worlds()[0].status == static_cast<std::uint8_t>(WorldStatus::Medium));

    CHECK(account.WorldSelectOk(0));
    CHECK(account.state() == AccountState::AwaitingWorldSelectAck);
    CHECK(writes.size() == 5);
    CHECK(writes[4][0] == 3);
    const auto selection = DecodeClientFrame(writes[4], verifier);
    CHECK(selection.opcode == kWorldSelectRequest.wire);
    CHECK(selection.payload == ByteVector{0});

    account.ProcessNetMsg(ServerFrame(kWorldSelectAck.wire, WorldTransferPayload()));
    CHECK(account.state() == AccountState::WorldTransferReady);
    CHECK(account.worldTransfer().has_value());
    CHECK(account.worldTransfer()->status == static_cast<std::uint8_t>(WorldStatus::Low));
    CHECK(account.worldTransfer()->host == "127.0.0.1");
    CHECK(account.worldTransfer()->port == 9110);
    CHECK(account.worldTransfer()->userId == PackLoginUserId("test"));
    for (std::size_t i = 0; i < account.worldTransfer()->validation.size(); ++i) {
        CHECK(account.worldTransfer()->validation[i] == static_cast<Byte>(i));
    }
}

void TestFragmentedServerFrame() {
    std::vector<ByteVector> writes;
    AccountFrameWork account([&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    account.OnConnected();
    constexpr std::uint16_t seed = 400;
    auto encoded = ServerFrame(kSeedAck.wire, SeedPayload(seed));
    CHECK(encoded.size() > 2);

    account.ProcessNetMsg(ByteView(encoded.data(), 2));
    CHECK(account.state() == AccountState::AwaitingSeed);
    CHECK(writes.empty());

    account.ProcessNetMsg(ByteView(encoded.data() + 2, encoded.size() - 2));
    CHECK(account.state() == AccountState::AwaitingVersionAck);
    CHECK(writes.size() == 1);
}

void TestMalformedWorldListFails() {
    std::vector<ByteVector> writes;
    AccountFrameWork account([&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    constexpr std::uint16_t seed = 5;
    XorCipher verifier(seed);
    ReachReadyForLogin(account, writes, seed, verifier);
    CHECK(account.TryUserLogin("test", "serial", "uid", "sid"));

    account.ProcessNetMsg(ServerFrame(kLoginAck.wire, ByteVector{1, 0, 'b', 'a', 'd'}));
    CHECK(account.state() == AccountState::Failed);
    CHECK(!account.error().empty());
}

void TestOversizedIdentityRejectedWithoutTransmit() {
    std::vector<ByteVector> writes;
    AccountFrameWork account([&](ByteView bytes) {
        writes.emplace_back(bytes.begin(), bytes.end());
    });

    constexpr std::uint16_t seed = 77;
    XorCipher verifier(seed);
    ReachReadyForLogin(account, writes, seed, verifier);
    const auto before = writes.size();

    CHECK(!account.TryUserLogin(std::string(kUsernameWidth + 1, 'x'), "serial", "uid", "sid"));
    CHECK(account.state() == AccountState::Failed);
    CHECK(writes.size() == before);
}

} // namespace

int main() {
    TestSeedVersionLoginAndXTrapOrder();
    TestWorldListAndSelection();
    TestFragmentedServerFrame();
    TestMalformedWorldListFails();
    TestOversizedIdentityRejectedWithoutTransmit();
    std::cout << "ACCOUNT_FRAMEWORK_TESTS=PASS\n";
    return 0;
}
