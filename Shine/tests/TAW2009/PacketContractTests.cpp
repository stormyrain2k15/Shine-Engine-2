#include "TestSupport.h"
#include "Protocol/TAW2009/AvatarPackets.h"
#include "Protocol/TAW2009/LoginPackets.h"
#include "Protocol/TAW2009/ZonePackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <algorithm>
#include <cstddef>
#include <string>

int main() {
    using namespace Shine;
    namespace TAW = Shine::Protocol::TAW2009;
    namespace TW = Shine::Protocol::TW2012;

    static_assert(TAW::kLoginRequestWire == 0x0C06);
    static_assert(TAW::kLoginFailAckWire == 0x0C09);
    static_assert(TAW::kLoginAckWire == 0x0C0A);
    static_assert(TAW::kWorldSelectRequestWire == 0x0C0B);
    static_assert(TAW::kWorldSelectAckWire == 0x0C0C);
    static_assert(TAW::kLoginWorldRequestWire == 0x0C0F);
    static_assert(TAW::kLoginWorldAckWire == 0x0C14);
    static_assert(TW::kCharacterLoginRequest.wire == 0x1001);
    static_assert(TW::kCharacterLoginAck.wire == 0x1003);
    static_assert(TAW::kMapLoginRequestWire == 0x1801);
    static_assert(TAW::kMapLoginAckWire == 0x1802);
    static_assert(TAW::kMapLoginCompleteWire == 0x1803);

    CHECK(TAW::kLoginUserIdWidth == 18);
    CHECK(TAW::kLoginPasswordWidth == 16);
    CHECK(TAW::kLoginPayloadSize == 34);
    CHECK(TAW::kLoginWorldPayloadSize == 18);
    CHECK(TAW::kWorldSelectAckPayloadSize == 21);
    CHECK(TAW::kAvatarRecordSize == 0x75);
    CHECK(TAW::kMaximumAvatarCount == 4);
    CHECK(TAW::kMapLoginRequestPayloadSize == 18);
    CHECK(TAW::kMapLoginAckPayloadSize == 238);
    CHECK(TAW::kMapLoginCompletePayloadSize == 32);
    CHECK(TW::kMapLoginChecksumOffset == TAW::kMapLoginRequestPayloadSize);
    CHECK(TW::kMapLoginAckPayloadSize == TAW::kMapLoginAckPayloadSize);

    ByteVector login(TAW::kLoginPayloadSize, 0);
    const std::string user = "test-account";
    const std::string password = "secret";
    std::copy(user.begin(), user.end(), login.begin());
    std::copy(password.begin(), password.end(),
              login.begin() + static_cast<std::ptrdiff_t>(TAW::kLoginUserIdWidth));

    auto parsedLogin = TAW::ParseLoginRequest(login);
    CHECK(parsedLogin.ok());
    if (parsedLogin.ok()) {
        CHECK(parsedLogin.value().username == user);
        CHECK(parsedLogin.value().password == password);
    }
    CHECK(!TAW::ParseLoginRequest(ByteVector(TAW::kLoginPayloadSize - 1, 0)).ok());
    CHECK(!TAW::ParseLoginRequest(ByteVector(TAW::kLoginPayloadSize + 1, 0)).ok());

    ByteVector loginWorld(TAW::kLoginWorldPayloadSize, 0);
    std::copy(user.begin(), user.begin() + 12, loginWorld.begin());
    loginWorld[16] = 0x34;
    loginWorld[17] = 0x12;
    auto parsedLoginWorld = TAW::ParseLoginWorldRequest(loginWorld);
    CHECK(parsedLoginWorld.ok());
    if (parsedLoginWorld.ok()) {
        CHECK(parsedLoginWorld.value().userId[0] == 't');
        CHECK(parsedLoginWorld.value().userId[11] == 't');
        CHECK(parsedLoginWorld.value().clientHandle == 0x1234);
    }
    CHECK(!TAW::ParseLoginWorldRequest(ByteVector(17, 0)).ok());
    CHECK(!TAW::ParseLoginWorldRequest(ByteVector(19, 0)).ok());

    auto worldAck = TAW::EncodeWorldSelectAck(0x06, "127.0.0.1", 9110, 0x1234);
    CHECK(worldAck.ok());
    if (worldAck.ok()) {
        CHECK(worldAck.value().size() == 21);
        CHECK(worldAck.value()[0] == 0x06);
        CHECK(worldAck.value()[17] == 0x96);
        CHECK(worldAck.value()[18] == 0x23);
        CHECK(worldAck.value()[19] == 0x34);
        CHECK(worldAck.value()[20] == 0x12);
    }
    CHECK(!TAW::EncodeWorldSelectAck(0x06, "12345678901234567", 9110, 1).ok());

    ByteVector internal(3 + TAW::kTW2012AvatarRecordSize, 0);
    internal[0] = 0x78;
    internal[1] = 0x56;
    internal[2] = 1;
    for (std::size_t i = 0; i < TAW::kTW2012AvatarRecordSize; ++i) {
        internal[3 + i] = static_cast<Byte>(i);
    }

    auto roster = TAW::ConvertAvatarListFromTW2012(internal);
    CHECK(roster.ok());
    if (roster.ok()) {
        CHECK(roster.value().size() == 3 + TAW::kAvatarRecordSize);
        CHECK(roster.value()[0] == 0x78);
        CHECK(roster.value()[1] == 0x56);
        CHECK(roster.value()[2] == 1);

        const ByteView source(internal.data() + 3, TAW::kTW2012AvatarRecordSize);
        const ByteView converted(roster.value().data() + 3, TAW::kAvatarRecordSize);
        CHECK(std::equal(converted.begin(), converted.begin() + 0x59, source.begin()));
        CHECK(std::equal(converted.begin() + 0x59, converted.end(), source.begin() + 0x5B));
        CHECK(converted[0x58] == source[0x58]);
        CHECK(converted[0x59] == source[0x5B]);
        CHECK(converted[0x74] == source[0x76]);
    }

    ByteVector malformed = internal;
    malformed.pop_back();
    CHECK(!TAW::ConvertAvatarListFromTW2012(malformed).ok());

    ByteVector five(3 + 5 * TAW::kTW2012AvatarRecordSize, 0);
    five[2] = 5;
    CHECK(!TAW::ConvertAvatarListFromTW2012(five).ok());

    ByteVector failure{0x34, 0x12, 0xFF};
    auto convertedFailure = TAW::ConvertAvatarListFromTW2012(failure);
    CHECK(convertedFailure.ok());
    if (convertedFailure.ok()) CHECK(convertedFailure.value() == failure);

    return FinishTests("TAW2009PacketContractTests");
}
