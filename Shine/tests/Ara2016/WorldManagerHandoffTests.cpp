#include "TestSupport.h"
#include "Protocol/Ara2016/WorldHandoffPackets.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "TW2012/WorldManager/ClientProfileBridge.h"
#include "TW2012/WorldManager/Config.h"
#include "TW2012/WorldManager/TransferRegistry.h"

#include <filesystem>
#include <fstream>
#include <string>

int main() {
    using namespace Shine;
    namespace ARA = Shine::Protocol::Ara2016;
    using namespace Shine::Protocol::TW2012;
    using namespace Shine::TW2012::WorldManager;

    CHECK(LoginWorldRequestOpcode(ClientProfile::Ara2016) == ARA::kLoginWorldRequestWire);
    CHECK(LoginWorldRequestOpcode(ClientProfile::Ara2016) == 0x0C0F);
    CHECK(IsLoginWorldRequest(ClientProfile::Ara2016, ARA::kLoginWorldRequestWire));
    CHECK(!IsLoginWorldRequest(ClientProfile::Ara2016, 0x0C0D));

    const auto path = std::filesystem::temp_directory_path() / "shine-ara2016-wm.toml";
    {
        std::ofstream out(path, std::ios::trunc);
        out << "client_profile = \"ara2016\"\n";
    }
    auto config = LoadConfig(path);
    CHECK(config.ok());
    if (config.ok()) {
        CHECK(config.value().clientProfile == ClientProfile::Ara2016);
        CHECK(std::string(ClientProfileName(config.value().clientProfile)) == "ara2016");
    }
    std::filesystem::remove(path);

    std::uint32_t randState = 0x5A3C5A5FU;
    const auto validation = GenerateTransferValidation(23, randState);
    const ARA::WillLoginRequest transfer{
        .clientHandle = 0x4321,
        .worldId = 0,
        .userNo = 42,
        .userId = "aqua2",
        .validation = validation,
        .spawnApps = "Original",
    };
    const ARA::LoginWorldRequest loginWorld{
        .userId = transfer.userId,
        .validation = transfer.validation,
    };

    auto encoded = ARA::EncodeLoginWorldRequest(loginWorld);
    CHECK(encoded.ok());
    if (encoded.ok()) {
        CHECK(encoded.value().size() == 320);
        auto parsed = ARA::ParseLoginWorldRequest(encoded.value());
        CHECK(parsed.ok());
        if (parsed.ok()) {
            CHECK(parsed.value().userId == transfer.userId);
            CHECK(parsed.value().validation == transfer.validation);
        }
    }

    TransferRegistry transfers;
    CHECK(transfers.Add(transfer));
    CHECK(transfers.size() == 1);

    auto wrongUser = loginWorld;
    wrongUser.userId = "other";
    CHECK(!transfers.Consume(wrongUser).has_value());
    CHECK(transfers.size() == 1);

    auto wrongValidation = loginWorld;
    wrongValidation.validation[10] ^= 0x5A;
    CHECK(!transfers.Consume(wrongValidation).has_value());
    CHECK(transfers.size() == 1);

    CHECK(transfers.Consume(loginWorld).value_or(0) == transfer.userNo);
    CHECK(transfers.size() == 0);
    CHECK(!transfers.Consume(loginWorld).has_value());

    return FinishTests("Ara2016WorldManagerHandoffTests");
}
