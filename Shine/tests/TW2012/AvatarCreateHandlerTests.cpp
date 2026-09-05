#include "TestSupport.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/CharacterService/AvatarCreateHandler.h"
#include "TW2012/CharacterService/CharacterRepository.h"
#include "TW2012/CharacterService/DefaultCharacterData.h"

#include <vector>

namespace {
class FakeRepository final : public Shine::TW2012::CharacterService::ICharacterRepository {
public:
    Shine::Result<std::vector<Shine::Protocol::TW2012::AvatarInformation>> List(
        std::uint32_t accountId) override {
        listedAccount = accountId;
        return Shine::Result<std::vector<Shine::Protocol::TW2012::AvatarInformation>>::Success(avatars);
    }

    std::int32_t Create(
        std::uint32_t accountId,
        std::uint8_t worldId,
        std::uint8_t adminLevel,
        const Shine::Protocol::TW2012::AvatarCreateRequest& request) override {
        createdAccount = accountId;
        createdWorld = worldId;
        createdAdminLevel = adminLevel;
        createdName = request.name;
        return createResult;
    }

    Shine::Result<Shine::Protocol::TW2012::CharacterStateData> LoadState(
        std::int32_t) override {
        return Shine::Result<Shine::Protocol::TW2012::CharacterStateData>::Failure(
            "unused fake character state");
    }

    std::int32_t createResult{77};
    std::uint32_t createdAccount{};
    std::uint8_t createdWorld{};
    std::uint8_t createdAdminLevel{};
    std::string createdName;
    std::uint32_t listedAccount{};
    std::vector<Shine::Protocol::TW2012::AvatarInformation> avatars;
};

Shine::Protocol::TW2012::AvatarCreateRequest StormyRequest() {
    Shine::Protocol::TW2012::AvatarCreateRequest request;
    request.slot = 0;
    request.name = "Stormy";
    request.race = 1;
    request.classId = 16;
    request.gender = 0;
    request.hair = 0;
    request.hairColor = 0;
    request.face = 1;
    return request;
}

Shine::Protocol::TW2012::AvatarInformation StormyAvatar() {
    Shine::Protocol::TW2012::AvatarInformation avatar;
    avatar.charNo = 77;
    avatar.name = "Stormy";
    avatar.level = 1;
    avatar.slot = 0;
    avatar.map = "RouN";
    avatar.loginZone = "RouN";
    avatar.x = 5979;
    avatar.y = 5276;
    avatar.race = 1;
    avatar.classId = 16;
    avatar.gender = 0;
    avatar.hair = 0;
    avatar.hairColor = 0;
    avatar.face = 1;
    return avatar;
}
}

int main() {
    using namespace Shine;
    using namespace Shine::Protocol;
    using namespace Shine::Protocol::TW2012;
    using namespace Shine::TW2012::CharacterService;

    const auto mage = DefaultCharacterDataForClass(16);
    CHECK(mage.has_value());
    if (mage.has_value()) {
        CHECK(mage->loginZone == "RouN");
        CHECK(mage->x == 5979);
        CHECK(mage->y == 5276);
        CHECK(mage->hp == 999);
        CHECK(mage->sp == 999);
        CHECK(mage->hpStones == 11);
        CHECK(mage->spStones == 15);
        CHECK(mage->money == 0);
    }
    const auto fighter = DefaultCharacterDataForClass(1);
    CHECK(fighter.has_value());
    if (fighter.has_value()) {
        CHECK(fighter->hpStones == 15);
        CHECK(fighter->spStones == 7);
    }
    const auto cleric = DefaultCharacterDataForClass(6);
    CHECK(cleric.has_value());
    if (cleric.has_value()) {
        CHECK(cleric->hpStones == 14);
        CHECK(cleric->spStones == 10);
    }
    const auto archer = DefaultCharacterDataForClass(11);
    CHECK(archer.has_value());
    if (archer.has_value()) {
        CHECK(archer->hpStones == 13);
        CHECK(archer->spStones == 10);
    }
    CHECK(DefaultCharacterDataForClass(21).has_value());
    CHECK(!DefaultCharacterDataForClass(31).has_value());

    const auto requestPayload = EncodeAvatarCreateDataRequest(AvatarCreateDataRequest{
        .sessionHandle = 0x1234,
        .accountId = 6,
        .createWorld = 0,
        .adminLevel = 0,
        .clientData = StormyRequest(),
    });
    CHECK(requestPayload.ok());

    FakeRepository repository;
    repository.avatars.push_back(StormyAvatar());
    AvatarCreateHandler handler(repository);

    if (requestPayload.ok()) {
        const auto response = handler.Handle(Frame{kAvatarCreateDataRequest.wire, requestPayload.value()});
        CHECK(response.ok());
        if (response.ok()) {
            CHECK(response.value().opcode == kAvatarCreateDataSuccessAck.wire);
            const auto info = ValidateAvatarCreateDataSuccess(response.value().payload);
            CHECK(info.ok());
            if (info.ok()) CHECK(info.value().sessionHandle == 0x1234);
        }
    }
    CHECK(repository.createdAccount == 6);
    CHECK(repository.createdWorld == 0);
    CHECK(repository.createdAdminLevel == 0);
    CHECK(repository.createdName == "Stormy");
    CHECK(repository.listedAccount == 6);

    FakeRepository slotOccupied;
    slotOccupied.createResult = -1;
    AvatarCreateHandler failedHandler(slotOccupied);
    if (requestPayload.ok()) {
        const auto response = failedHandler.Handle(Frame{kAvatarCreateDataRequest.wire, requestPayload.value()});
        CHECK(response.ok());
        if (response.ok()) {
            CHECK(response.value().opcode == kAvatarCreateDataFailAck.wire);
            const auto failure = DecodeAvatarCreateDataFailure(response.value().payload);
            CHECK(failure.ok());
            if (failure.ok()) {
                CHECK(failure.value().sessionHandle == 0x1234);
                CHECK(failure.value().name == "Stormy");
                CHECK(failure.value().error == 0x0182);
            }
        }
    }

    FakeRepository missingCreated;
    missingCreated.createResult = 77;
    AvatarCreateHandler missingHandler(missingCreated);
    if (requestPayload.ok()) {
        const auto response = missingHandler.Handle(Frame{kAvatarCreateDataRequest.wire, requestPayload.value()});
        CHECK(!response.ok());
    }

    return FinishTests("TW2012AvatarCreateHandlerTests");
}
