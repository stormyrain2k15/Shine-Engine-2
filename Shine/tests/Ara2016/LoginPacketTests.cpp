#include "TestSupport.h"
#include "Protocol/Ara2016/LoginPackets.h"

#include <algorithm>
#include <cstdint>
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

void PutU16(Shine::ByteVector& payload, std::size_t offset, std::uint16_t value) {
    payload[offset] = static_cast<Shine::Byte>(value & 0xFF);
    payload[offset + 1] = static_cast<Shine::Byte>((value >> 8) & 0xFF);
}

void PutI32(Shine::ByteVector& payload, std::size_t offset, std::int32_t value) {
    const auto bits = static_cast<std::uint32_t>(value);
    payload[offset] = static_cast<Shine::Byte>(bits & 0xFF);
    payload[offset + 1] = static_cast<Shine::Byte>((bits >> 8) & 0xFF);
    payload[offset + 2] = static_cast<Shine::Byte>((bits >> 16) & 0xFF);
    payload[offset + 3] = static_cast<Shine::Byte>((bits >> 24) & 0xFF);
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

    static_assert(ARA::kUsPasswordCheckRequestWire == 0x0C5B);
    static_assert(ARA::kUsPasswordCheckAckWire == 0x0C5C);
    static_assert(ARA::kUsIpBlockRequestWire == 0x0C5D);
    static_assert(ARA::kUsIpBlockAckWire == 0x0C5E);
    static_assert(ARA::kUsPasswordCheckRequestPayloadSize == 338);
    static_assert(ARA::kUsPasswordCheckAckPayloadSize == 353);
    static_assert(ARA::kUsIpBlockRequestPayloadSize == 379);
    static_assert(ARA::kUsIpBlockAckPayloadSize == 356);

    static_assert(ARA::kUsPasswordCheckRequestClientHandleOffset == 0);
    static_assert(ARA::kUsPasswordCheckRequestUserNameOffset == 2);
    static_assert(ARA::kUsPasswordCheckRequestPasswordOffset == 262);
    static_assert(ARA::kUsPasswordCheckRequestUserIpOffset == 298);
    static_assert(ARA::kUsPasswordCheckRequestSpawnAppsOffset == 318);

    if (parsed.ok()) {
        const auto dbRequest = ARA::EncodeUsPasswordCheckRequest(
            parsed.value(), 0x1234, "127.0.0.1");
        CHECK(dbRequest.ok());
        if (dbRequest.ok()) {
            const auto& bytes = dbRequest.value();
            CHECK(bytes.size() == 338);
            CHECK(bytes[0] == 0x34);
            CHECK(bytes[1] == 0x12);
            CHECK(std::equal("aqua2", "aqua2" + 5, bytes.begin() + 2));
            CHECK(std::equal(
                "098f6bcd4621d373cade4e832627b4f6",
                "098f6bcd4621d373cade4e832627b4f6" + 32,
                bytes.begin() + 262));
            CHECK(std::equal("127.0.0.1", "127.0.0.1" + 9, bytes.begin() + 298));
            CHECK(std::equal("Original", "Original" + 8, bytes.begin() + 318));
        }
        CHECK(!ARA::EncodeUsPasswordCheckRequest(
            parsed.value(), 0x1234, "123.123.123.123456789").ok());
    }

    static_assert(ARA::kUsPasswordCheckAckClientHandleOffset == 0);
    static_assert(ARA::kUsPasswordCheckAckStatusOffset == 2);
    static_assert(ARA::kUsPasswordCheckAckUserNoOffset == 4);
    static_assert(ARA::kUsPasswordCheckAckUserNameOffset == 8);
    static_assert(ARA::kUsPasswordCheckAckPasswordOffset == 268);
    static_assert(ARA::kUsPasswordCheckAckUserIpOffset == 304);
    static_assert(ARA::kUsPasswordCheckAckAuthIdOffset == 324);
    static_assert(ARA::kUsPasswordCheckAckBlockOffset == 325);
    static_assert(ARA::kUsPasswordCheckAckIsLoginableOffset == 329);
    static_assert(ARA::kUsPasswordCheckAckSpawnAppsOffset == 333);

    ByteVector nativeDbAck(ARA::kUsPasswordCheckAckPayloadSize, 0);
    PutU16(nativeDbAck, ARA::kUsPasswordCheckAckClientHandleOffset, 0x1234);
    PutU16(nativeDbAck, ARA::kUsPasswordCheckAckStatusOffset, 0x0041);
    PutI32(nativeDbAck, ARA::kUsPasswordCheckAckUserNoOffset, 77);
    PutFixed(nativeDbAck, ARA::kUsPasswordCheckAckUserNameOffset, 260, "aqua2");
    PutFixed(nativeDbAck, ARA::kUsPasswordCheckAckPasswordOffset, 36,
             "098f6bcd4621d373cade4e832627b4f6");
    PutFixed(nativeDbAck, ARA::kUsPasswordCheckAckUserIpOffset, 20, "127.0.0.1");
    nativeDbAck[ARA::kUsPasswordCheckAckAuthIdOffset] = 6;
    PutI32(nativeDbAck, ARA::kUsPasswordCheckAckBlockOffset, 0);
    PutI32(nativeDbAck, ARA::kUsPasswordCheckAckIsLoginableOffset, 1);
    PutFixed(nativeDbAck, ARA::kUsPasswordCheckAckSpawnAppsOffset, 20, "Original");

    const auto dbAck = ARA::ParseUsPasswordCheckAck(nativeDbAck);
    CHECK(dbAck.ok());
    if (dbAck.ok()) {
        CHECK(dbAck.value().clientHandle == 0x1234);
        CHECK(dbAck.value().statusCode == 0x0041);
        CHECK(dbAck.value().userNo == 77);
        CHECK(dbAck.value().userName == "aqua2");
        CHECK(dbAck.value().passwordField == "098f6bcd4621d373cade4e832627b4f6");
        CHECK(dbAck.value().userIp == "127.0.0.1");
        CHECK(dbAck.value().authId == 6);
        CHECK(dbAck.value().block == 0);
        CHECK(dbAck.value().isLoginable == 1);
        CHECK(dbAck.value().spawnApps == "Original");
    }
    CHECK(!ARA::ParseUsPasswordCheckAck(ByteVector(352, 0)).ok());
    CHECK(!ARA::ParseUsPasswordCheckAck(ByteVector(354, 0)).ok());

    static_assert(ARA::kUsIpBlockRequestLoginDataOffset == 0);
    static_assert(ARA::kUsIpBlockRequestUserNoOffset == 353);
    static_assert(ARA::kUsIpBlockRequestClientLookupKeyOffset == 357);
    static_assert(ARA::kUsIpBlockRequestUserIpOffset == 359);

    const auto ipBlockReq = ARA::EncodeUsIpBlockRequest(nativeDbAck, 0x4567, "127.0.0.1");
    CHECK(ipBlockReq.ok());
    if (ipBlockReq.ok()) {
        const auto& bytes = ipBlockReq.value();
        CHECK(bytes.size() == 379);
        CHECK(std::equal(nativeDbAck.begin(), nativeDbAck.end(), bytes.begin()));
        CHECK(bytes[353] == 77);
        CHECK(bytes[354] == 0);
        CHECK(bytes[355] == 0);
        CHECK(bytes[356] == 0);
        CHECK(bytes[357] == 0x67);
        CHECK(bytes[358] == 0x45);
        CHECK(std::equal("127.0.0.1", "127.0.0.1" + 9, bytes.begin() + 359));
    }
    CHECK(!ARA::EncodeUsIpBlockRequest(ByteVector(352, 0), 0x4567, "127.0.0.1").ok());

    static_assert(ARA::kUsIpBlockAckLoginDataOffset == 0);
    static_assert(ARA::kUsIpBlockAckClientLookupKeyOffset == 353);
    static_assert(ARA::kUsIpBlockAckBlockedOffset == 355);

    ByteVector nativeIpAck = nativeDbAck;
    nativeIpAck.resize(ARA::kUsIpBlockAckPayloadSize, 0);
    PutU16(nativeIpAck, ARA::kUsIpBlockAckClientLookupKeyOffset, 0x4567);
    nativeIpAck[ARA::kUsIpBlockAckBlockedOffset] = 1;

    const auto ipAck = ARA::ParseUsIpBlockAck(nativeIpAck);
    CHECK(ipAck.ok());
    if (ipAck.ok()) {
        CHECK(ipAck.value().loginData.userNo == 77);
        CHECK(ipAck.value().clientLookupKey == 0x4567);
        CHECK(ipAck.value().blocked == 1);
    }
    CHECK(!ARA::ParseUsIpBlockAck(ByteVector(355, 0)).ok());
    CHECK(!ARA::ParseUsIpBlockAck(ByteVector(357, 0)).ok());

    return FinishTests("Ara2016LoginPacketTests");
}
