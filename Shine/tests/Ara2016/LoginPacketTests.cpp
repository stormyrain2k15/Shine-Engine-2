#include "TestSupport.h"
#include "Protocol/Ara2016/LoginPackets.h"

#include <algorithm>
#include <string>
#include <string_view>

namespace {
void PutFixed(Shine::ByteVector& payload,
              std::size_t offset,
              std::size_t width,
              std::string_view value) {
    CHECK(value.size() <= width);
    const auto count = (std::min)(value.size(), width);
    std::copy_n(value.begin(), count, payload.begin() + static_cast<std::ptrdiff_t>(offset));
}
}

int main() {
    using namespace Shine;
    namespace ARA = Shine::Protocol::Ara2016;

    static_assert(ARA::kUsLoginRequestWire == 0x0C68);
    static_assert(ARA::kUsLoginPayloadSize == 316);
    static_assert(ARA::kUsUserNameOffset == 0);
    static_assert(ARA::kUsUserNameWidth == 260);
    static_assert(ARA::kUsPasswordFieldOffset == 260);
    static_assert(ARA::kUsPasswordFieldWidth == 36);
    static_assert(ARA::kUsSpawnAppsOffset == 296);
    static_assert(ARA::kUsSpawnAppsWidth == 20);
    static_assert(
        ARA::kUsUserNameWidth + ARA::kUsPasswordFieldWidth + ARA::kUsSpawnAppsWidth ==
        ARA::kUsLoginPayloadSize);

    ByteVector payload(ARA::kUsLoginPayloadSize, 0);
    PutFixed(payload, ARA::kUsUserNameOffset, ARA::kUsUserNameWidth, "aqua2");
    PutFixed(
        payload,
        ARA::kUsPasswordFieldOffset,
        ARA::kUsPasswordFieldWidth,
        "098f6bcd4621d373cade4e832627b4f6");
    PutFixed(payload, ARA::kUsSpawnAppsOffset, ARA::kUsSpawnAppsWidth, "Original");

    const auto parsed = ARA::ParseUsLoginRequest(payload);
    CHECK(parsed.ok());
    if (parsed.ok()) {
        CHECK(parsed.value().userName == "aqua2");
        CHECK(parsed.value().passwordField == "098f6bcd4621d373cade4e832627b4f6");
        CHECK(parsed.value().spawnApps == "Original");
        CHECK(ARA::IsLowerHexMd5(parsed.value().passwordField));
    }

    auto shortPayload = payload;
    shortPayload.pop_back();
    CHECK(!ARA::ParseUsLoginRequest(shortPayload).ok());

    auto longPayload = payload;
    longPayload.push_back(0);
    CHECK(!ARA::ParseUsLoginRequest(longPayload).ok());

    ByteVector providerPayload(ARA::kUsLoginPayloadSize, 0);
    PutFixed(providerPayload, ARA::kUsUserNameOffset, ARA::kUsUserNameWidth, "provider-user");
    PutFixed(
        providerPayload,
        ARA::kUsPasswordFieldOffset,
        ARA::kUsPasswordFieldWidth,
        "provider-token-field");
    PutFixed(providerPayload, ARA::kUsSpawnAppsOffset, ARA::kUsSpawnAppsWidth, "Original");
    const auto provider = ARA::ParseUsLoginRequest(providerPayload);
    CHECK(provider.ok());
    if (provider.ok()) {
        CHECK(provider.value().passwordField == "provider-token-field");
        CHECK(!ARA::IsLowerHexMd5(provider.value().passwordField));
    }

    CHECK(!ARA::IsLowerHexMd5("098F6BCD4621D373CADE4E832627B4F6"));
    CHECK(!ARA::IsLowerHexMd5("098f6bcd4621d373cade4e832627b4f"));
    CHECK(!ARA::IsLowerHexMd5("098f6bcd4621d373cade4e832627b4fg"));

    static_assert(ARA::kXTrapRequestWire == 0x0C04);
    static_assert(ARA::kXTrapAckWire == 0x0C05);
    static_assert(ARA::kAraXTrapPayloadSize == 30);
    static_assert(ARA::kAraXTrapClientKeySize == 29);

    const ByteVector nativeXTrap{
        0x1D,
        '3','3','B','5','4','3','B','0','C','A','6','E','7','C','4','1',
        'E','5','D','1','D','0','6','5','1','3','0','7',0x00};
    const auto xtrap = ARA::ParseXTrapRequest(nativeXTrap);
    CHECK(xtrap.ok());
    if (xtrap.ok()) {
        CHECK(xtrap.value().clientKeyLength == 0x1D);
        CHECK(xtrap.value().clientKey == "33B543B0CA6E7C41E5D1D0651307");
    }

    auto shortXTrap = nativeXTrap;
    shortXTrap.pop_back();
    CHECK(!ARA::ParseXTrapRequest(shortXTrap).ok());

    auto badLengthXTrap = nativeXTrap;
    badLengthXTrap[0] = 0x1C;
    CHECK(!ARA::ParseXTrapRequest(badLengthXTrap).ok());

    auto missingNulXTrap = nativeXTrap;
    missingNulXTrap.back() = 'X';
    CHECK(!ARA::ParseXTrapRequest(missingNulXTrap).ok());

    CHECK(ARA::EncodeXTrapAck() == ByteVector({0x01}));

    return FinishTests("Ara2016LoginPacketTests");
}
