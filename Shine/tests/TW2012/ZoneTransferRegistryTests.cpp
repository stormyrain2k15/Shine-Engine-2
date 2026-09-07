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
    constexpr std::uint16_t wmHandle = 0x36B0;

    CHECK(registry.Prepare(6, 18, lizzie, wmHandle));
    CHECK(!registry.Prepare(0, 18, lizzie, wmHandle));
    CHECK(!registry.Prepare(6, 0, lizzie, wmHandle));
    CHECK(!registry.Prepare(6, 18, lizzie, 0));

    // A Zone may only claim the prepared character using the WM handle that
    // the client received in its character-select roster. This is the same
    // handle the client later echoes in MAP_LOGIN_REQ/0x104B.
    CHECK(!registry.Register(lizzie, static_cast<std::uint16_t>(wmHandle + 1), 0x0042).has_value());

    auto registration = registry.Register(lizzie, wmHandle, 0x0042);
    CHECK(registration.has_value());
    if (registration) {
        CHECK(registration->accountId == 6);
        CHECK(registration->charNo == 18);
        CHECK(registration->worldManagerHandle == wmHandle);
        CHECK(registration->playerHandle == 0x0042);

        // Successful TW retail runtime returned userReg=6 and charReg=25 for
        // account 6 / Aqua charNo 25. These are the existing registration
        // identities, not a synthetic counter owned by the handoff bridge.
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

    CHECK(!registry.Register(CharacterId("Stormy"), wmHandle, 0x0043).has_value());

    return FinishTests("TW2012ZoneTransferRegistryTests");
}
