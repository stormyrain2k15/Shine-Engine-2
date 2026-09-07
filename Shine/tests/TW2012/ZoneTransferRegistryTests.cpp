#include "TestSupport.h"
#include "TW2012/WorldManager/ZoneTransferRegistry.h"

#include <array>
#include <string>

using namespace Shine;
using namespace Shine::TW2012::WorldManager;

namespace {
std::array<Byte, 16> CharacterId(const std::string& text) {
    std::array<Byte, 16> out{};
    for (std::size_t i = 0; i < text.size() && i < out.size(); ++i) {
        out[i] = static_cast<Byte>(text[i]);
    }
    return out;
}
}

int main() {
    ZoneTransferRegistry registry;
    const auto lizzie = CharacterId("LizzieBorden");

    CHECK(registry.Prepare(6, 18, lizzie));
    CHECK(!registry.Prepare(0, 18, lizzie));
    CHECK(!registry.Prepare(6, 0, lizzie));

    auto registration = registry.Register(lizzie, 0, 0x0042);
    CHECK(registration.has_value());
    if (registration) {
        CHECK(registration->accountId == 6);
        CHECK(registration->charNo == 18);
        CHECK(registration->playerHandle == 0x0042);

        // Successful TW retail runtime returned userReg=6 and charReg=25 for
        // account 6 / Aqua charNo 25. Lock that behavior: these are the
        // existing user/character registration identities, not a synthetic
        // counter owned by the Zone handoff bridge.
        CHECK(registration->userRegistrationNumber == 6);
        CHECK(registration->characterRegistrationNumber == 18);

        auto validated = registry.ValidateCharacterDataRequest(
            registration->characterRegistrationNumber, lizzie, 0x0042);
        CHECK(validated.has_value());
        if (validated) CHECK(validated->charNo == 18);

        CHECK(!registry.ValidateCharacterDataRequest(
            registration->characterRegistrationNumber + 1U, lizzie, 0x0042).has_value());
        CHECK(!registry.ValidateCharacterDataRequest(
            registration->characterRegistrationNumber, lizzie, 0x0043).has_value());
    }

    CHECK(!registry.Register(CharacterId("Stormy"), 0, 0x0043).has_value());

    return FinishTests("TW2012ZoneTransferRegistryTests");
}
