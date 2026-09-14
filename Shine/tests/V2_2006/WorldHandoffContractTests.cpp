#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/V2_2006/LoginPackets.h"
#include "TW2012/WorldManager/TransferRegistry.h"

#include <cstdint>
#include <cstdlib>
#include <string>

namespace {
void Check(bool value) {
    if (!value) std::abort();
}
}

int main() {
    using namespace Shine;
    using namespace Shine::Protocol::TW2012;
    using namespace Shine::TW2012::WorldManager;

    std::uint32_t randState = 0x5A3C5A5FU;
    const auto validation = GenerateTransferValidation(1, randState);
    const auto token = FoldTransferValidation(validation);
    Check(token == 1);

    const auto selectAck = Shine::Protocol::V2_2006::EncodeWorldSelectAckPayload(
        static_cast<std::uint8_t>(WorldStatus::Low), "127.0.0.1", 9110, token);
    Check(selectAck.ok());
    if (selectAck.ok()) {
        const auto& payload = selectAck.value();
        Check(payload.size() == Shine::Protocol::V2_2006::kWorldSelectAckPayloadSize);
        Check(payload[0] == static_cast<Byte>(WorldStatus::Low));
        Check(payload[17] == 0x96);
        Check(payload[18] == 0x23);
        Check(payload[19] == 0x01);
        Check(payload[20] == 0x00);
    }

    ByteVector loginWorldPayload(Shine::Protocol::V2_2006::kLoginWorldPayloadSize, 0);
    const std::string user = "test";
    for (std::size_t i = 0; i < user.size(); ++i) {
        loginWorldPayload[i] = static_cast<Byte>(user[i]);
    }
    loginWorldPayload[16] = static_cast<Byte>(token & 0xFFU);
    loginWorldPayload[17] = static_cast<Byte>((token >> 8U) & 0xFFU);

    const auto parsed = Shine::Protocol::V2_2006::ParseLoginWorldRequest(loginWorldPayload);
    Check(parsed.ok());
    if (!parsed.ok()) return 1;
    Check(parsed.value().token == token);

    TransferRegistry transfers;
    const WillLoginRequest prepared{
        .clientHandle = 7,
        .worldId = 0,
        .userNo = 3,
        .userId = PackLoginUserId("test"),
        .validation = validation,
    };
    Check(transfers.Add(prepared));
    Check(transfers.ConsumeLegacy(parsed.value().accountId, parsed.value().token).value_or(0) == 3);
    Check(transfers.size() == 0);

    return 0;
}
