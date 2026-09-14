#include "Protocol/V2_2006/LoginPackets.h"

#include <algorithm>
#include <string>

int main() {
    using namespace Shine;
    using namespace Shine::Protocol::V2_2006;

    ByteVector worldList{1, 0};
    const std::string name = "Sweet Alliance";
    worldList.insert(worldList.end(), name.begin(), name.end());
    worldList.insert(worldList.end(), 16 - name.size(), 0);
    worldList.push_back(2);

    const auto encoded = EncodeLoginAckPayload(
        "crystal", ByteView(worldList.data(), worldList.size()));
    if (!encoded.ok()) return 1;

    const auto& payload = encoded.value();
    if (payload.size() != 35) return 2;
    if (!std::equal(payload.begin(), payload.begin() + 7, "crystal")) return 3;
    if (!std::all_of(payload.begin() + 7, payload.begin() + 16,
                     [](Byte value) { return value == 0; })) return 4;
    if (!std::equal(worldList.begin(), worldList.end(), payload.begin() + 16)) return 5;

    if (EncodeLoginAckPayload(
            "account-name-over-16", ByteView(worldList.data(), worldList.size())).ok()) return 6;

    return 0;
}
