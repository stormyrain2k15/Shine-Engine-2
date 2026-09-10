#include "TestSupport.h"
#include "Protocol/TW2012/LoginPackets.h"

#include <algorithm>
#include <string>

using namespace Shine;
using namespace Shine::Protocol::TW2012;

namespace {
void PutFixed(ByteVector& out, std::size_t offset, std::size_t width, const std::string& value) {
    std::copy(value.begin(), value.end(), out.begin() + static_cast<std::ptrdiff_t>(offset));
    for (std::size_t i = value.size(); i < width; ++i) out[offset + i] = 0;
}

ByteVector OracleTransferGuid() {
    return ByteVector{
        0x8F,0x08,0x81,0x7B,0x59,0x63,0x7C,0x7A,0x02,0x57,0xD0,0x71,0xB3,0x0D,0xD1,0x3C,
        0x17,0x10,0x95,0x79,0x98,0x43,0xCC,0x00,0x6B,0x2B,0x0A,0x29,0x23,0x0B,0xA8,0x19,
        0x9B,0x3E,0x69,0x51,0x7C,0x7A,0x80,0x67,0xAA,0x01,0xB9,0x01,0x59,0x7F,0xC0,0x10,
        0xA3,0x72,0xE7,0x2B,0xC5,0x3F,0xDA,0x6F,0x7F,0x5C,0x18,0x20,0x21,0x78,0x3F,0x57};
}
}

int main() {
    {
        ByteVector payload(100, 0);
        PutFixed(payload, 0, 36, "crystal");
        PutFixed(payload, 36, 36, "serial-pass");
        PutFixed(payload, 72, 20, "uid-value");
        PutFixed(payload, 92, 8, "sid");
        auto parsed = ParseLoginRequest(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().username == "crystal");
            CHECK(parsed.value().serial == "serial-pass");
            CHECK(parsed.value().uid == "uid-value");
            CHECK(parsed.value().sid == "sid");
        }
    }

    {
        CHECK(!ParseLoginRequest(ByteVector(99, 0)).ok());
        CHECK(!ParseLoginRequest(ByteVector(101, 0)).ok());
    }

    {
        ByteVector payload(100, 0);
        payload[0] = 'A'; payload[1] = 0; payload[2] = 'B';
        auto parsed = ParseLoginRequest(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().username.size() == 3);
            CHECK(parsed.value().username[0] == 'A');
            CHECK(parsed.value().username[1] == '\0');
            CHECK(parsed.value().username[2] == 'B');
        }
    }

    {
        const auto guid = OracleTransferGuid();
        ByteVector payload(18, 0);
        const std::string user = "test";
        std::copy(user.begin(), user.end(), payload.begin());
        payload.insert(payload.end(), guid.begin(), guid.end());
        CHECK(payload.size() == 82);

        auto parsed = ParseLoginWorldRequest(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().userId == PackLoginUserId("test"));
            CHECK(ByteVector(parsed.value().validation.begin(), parsed.value().validation.end()) == guid);
        }

        CHECK(!ParseLoginWorldRequest(ByteVector(81, 0)).ok());
        CHECK(!ParseLoginWorldRequest(ByteVector(83, 0)).ok());
    }

    {
        std::uint32_t randState = 0x5A3C5A5FU;
        const auto validation = GenerateTransferValidation(1, randState);
        const auto oracle = OracleTransferGuid();
        CHECK(ByteVector(validation.begin(), validation.end()) == oracle);
        CHECK(FoldTransferValidation(validation) == 1);
        CHECK(kWillLoginRequest.wire == 0x0C0D);
        CHECK(kWillLoginAck.wire == 0x0C0E);

        const WillLoginRequest request{
            .clientHandle = 0x1234,
            .worldId = 0,
            .userNo = 6,
            .userId = PackLoginUserId("test"),
            .validation = validation,
        };
        const auto encoded = EncodeWillLoginRequest(request);
        CHECK(encoded.size() == kWillLoginRequestPayloadSize);
        auto decoded = DecodeWillLoginRequest(encoded);
        CHECK(decoded.ok());
        if (decoded.ok()) {
            CHECK(decoded.value().clientHandle == request.clientHandle);
            CHECK(decoded.value().worldId == request.worldId);
            CHECK(decoded.value().userNo == request.userNo);
            CHECK(decoded.value().userId == request.userId);
            CHECK(decoded.value().validation == request.validation);
        }

        const auto ack = EncodeWillLoginAck(request, true);
        CHECK(ack.size() == kWillLoginAckPayloadSize);
        auto decodedAck = DecodeWillLoginAck(ack);
        CHECK(decodedAck.ok());
        if (decodedAck.ok()) {
            CHECK(decodedAck.value().ok);
            CHECK(decodedAck.value().request.validation == request.validation);
        }
        CHECK(!DecodeWillLoginRequest(ByteVector(88, 0)).ok());
        CHECK(!DecodeWillLoginAck(ByteVector(89, 0)).ok());
    }

    {
        const WorldEntry world{1, "Sweet Alliance", WorldStatus::Empty};
        auto payload = EncodeWorldListPayload(std::span<const WorldEntry>(&world, 1));
        CHECK(payload.ok());
        if (payload.ok()) {
            const ByteVector expected{0x01,0x01,'S','w','e','e','t',' ','A','l','l','i','a','n','c','e',0x00,0x00,0x02};
            CHECK(payload.value() == expected);
        }
    }

    {
        const WorldEntry tooLong{1, "12345678901234567", WorldStatus::Empty};
        CHECK(!EncodeWorldListPayload(std::span<const WorldEntry>(&tooLong, 1)).ok());
    }

    {
        const auto guid = OracleTransferGuid();
        auto payload = EncodeWorldSelectAck(WorldStatus::Low, "127.0.0.1", 9110, guid);
        CHECK(payload.ok());
        if (payload.ok()) {
            CHECK(payload.value().size() == 83);
            CHECK(payload.value()[0] == static_cast<Byte>(WorldStatus::Low));
            const std::string host(
                reinterpret_cast<const char*>(payload.value().data() + 1), 9);
            CHECK(host == "127.0.0.1");
            CHECK(payload.value()[17] == 0x96);
            CHECK(payload.value()[18] == 0x23);
            CHECK(std::equal(guid.begin(), guid.end(), payload.value().begin() + 19));
        }
        CHECK(!EncodeWorldSelectAck(WorldStatus::Low, "12345678901234567", 9110, guid).ok());
        CHECK(!EncodeWorldSelectAck(WorldStatus::Low, "127.0.0.1", 9110, ByteVector(63, 0)).ok());
    }

    {
        auto seed = EncodeSeedPosition(291);
        CHECK(seed.ok());
        if (seed.ok()) CHECK(seed.value() == ByteVector{0x23, 0x01});
        CHECK(!EncodeSeedPosition(499).ok());
        CHECK(EncodeAllowed(true) == ByteVector{0x01, 0x00});
        CHECK(EncodeAllowed(false) == ByteVector{0x00, 0x00});
        CHECK(EncodeLoginError(LoginError::InvalidIDOrPassword) == ByteVector{0x45, 0x00});
    }

    return FinishTests("TW2012LoginPacketTests");
}
