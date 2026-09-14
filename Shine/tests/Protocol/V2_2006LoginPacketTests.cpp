#include "TestSupport.h"
#include "Protocol/V2_2006/LoginPackets.h"

#include <algorithm>
#include <cstddef>
#include <string>

using namespace Shine;
using namespace Shine::Protocol::V2_2006;

namespace {
void Put(ByteVector& payload, std::size_t offset, std::string_view value) {
    std::copy(value.begin(), value.end(),
              payload.begin() + static_cast<std::ptrdiff_t>(offset));
}
}

int main() {
    {
        ByteVector payload(kLoginPayloadSize, 0);
        Put(payload, 0, "crystal");
        Put(payload, kAccountIdWidth, "fiesta");

        const auto parsed = ParseLoginRequest(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().accountId == "crystal");
            CHECK(parsed.value().password == "fiesta");
        }
        CHECK(kLoginRequestWire == 0x0C06);
        CHECK(kAccountIdWidth == 16);
        CHECK(kPasswordWidth == 16);
        CHECK(kLoginPayloadSize == 32);
    }

    {
        ByteVector payload(kLoginPayloadSize, 0);
        payload[0] = 'a';
        payload[1] = 'b';
        payload[2] = 0;
        payload[3] = 'x';
        payload[kAccountIdWidth] = 'p';
        payload[kAccountIdWidth + 1] = 'w';
        payload[kAccountIdWidth + 2] = 0;
        payload[kAccountIdWidth + 3] = 'x';

        const auto parsed = ParseLoginRequest(payload);
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().accountId == "ab");
            CHECK(parsed.value().password == "pw");
        }
    }

    {
        const auto shortPayload = ParseLoginRequest(ByteVector(kLoginPayloadSize - 1, 0));
        CHECK(!shortPayload.ok());
    }

    {
        const auto longPayload = ParseLoginRequest(ByteVector(kLoginPayloadSize + 1, 0));
        CHECK(!longPayload.ok());
    }

    return FinishTests("V2_2006LoginPacketTests");
}
