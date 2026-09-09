#include "TestSupport.h"
#include "Protocol/TW2012/ItemDbPackets.h"
#include "TW2012/CharacterService/ItemDbHandler.h"

using namespace Shine;
using namespace Shine::Protocol;
using namespace Shine::Protocol::TW2012;
using namespace Shine::TW2012::CharacterService;

namespace {
class FakeRepository final : public ICharacterRepository {
public:
    Result<std::vector<AvatarInformation>> List(std::uint32_t) override {
        return Result<std::vector<AvatarInformation>>::Success({});
    }
    std::int32_t Create(
        std::uint32_t, std::uint8_t, std::uint8_t,
        const AvatarCreateRequest&) override { return 0; }
    Result<CharacterStateData> LoadState(std::int32_t) override {
        return Result<CharacterStateData>::Failure("unused");
    }

    ItemRelocateStatus RelocateItem(const DurableItemRelocateRequest& request) override {
        last = request;
        ++calls;
        return status;
    }

    ItemRelocateStatus status{ItemRelocateStatus::Success};
    DurableItemRelocateRequest last{};
    int calls{};
};

ItemDbRelocateRequest MakeRequest() {
    ItemDbRelocateRequest request;
    request.route = ZoneRouteHeader{0x1234U, 25U};
    request.ownerA = 25U;
    request.ownerB = 6U;
    request.lockIndex = 0x0042U;
    request.itemRegistrationNumber = 0x0000000100001234ULL;
    request.newLocation = PackItemStorage(6U, 3U);
    request.inventoryFrom = PackItemStorage(9U, 13U);
    request.fromItemId = 1500U;
    request.fromItemLot = 1U;
    return request;
}
}

int main() {
    FakeRepository repository;
    ItemDbHandler handler(repository);

    {
        const auto request = MakeRequest();
        auto response = handler.Handle(Frame{
            kItemDbRelocateRequest.wire,
            EncodeItemDbRelocateRequest(request)});
        CHECK(response.ok());
        CHECK(repository.calls == 1);
        CHECK(repository.last.itemKey == request.itemRegistrationNumber);
        CHECK(repository.last.ownerFrom == request.ownerA);
        CHECK(repository.last.ownerTo == request.ownerB);
        CHECK(repository.last.sourceLocation == request.inventoryFrom);
        CHECK(repository.last.destinationLocation == request.newLocation);
        CHECK(repository.last.itemId == request.fromItemId);
        CHECK(repository.last.lot == request.fromItemLot);
        if (response.ok()) {
            CHECK(response.value().opcode == 0x3429U);
            CHECK(response.value().payload == ByteVector({
                0x34U, 0x12U, 0x19U, 0x00U, 0x00U, 0x00U, 0x42U, 0x00U}));
        }
    }

    const struct {
        ItemRelocateStatus status;
        std::uint16_t error;
    } failures[] = {
        {ItemRelocateStatus::NotFound, 0x0247U},
        {ItemRelocateStatus::OwnerMismatch, 0x0248U},
        {ItemRelocateStatus::DatabaseFailure, 0x0249U},
    };
    for (const auto& failure : failures) {
        repository.status = failure.status;
        auto request = MakeRequest();
        auto response = handler.Handle(Frame{
            kItemDbRelocateRequest.wire,
            EncodeItemDbRelocateRequest(request)});
        CHECK(response.ok());
        if (response.ok()) {
            CHECK(response.value().opcode == 0x342AU);
            CHECK(response.value().payload.size() == 10U);
            CHECK(response.value().payload[6] == static_cast<Byte>(failure.error & 0xFFU));
            CHECK(response.value().payload[7] == static_cast<Byte>(failure.error >> 8U));
            CHECK(response.value().payload[8] == 0x42U);
            CHECK(response.value().payload[9] == 0x00U);
        }
    }

    {
        repository.status = ItemRelocateStatus::Success;
        const auto callsBefore = repository.calls;
        auto request = MakeRequest();
        request.itemRegistrationNumber = UINT64_MAX;
        auto response = handler.Handle(Frame{
            kItemDbRelocateRequest.wire,
            EncodeItemDbRelocateRequest(request)});
        CHECK(response.ok());
        CHECK(repository.calls == callsBefore);
        if (response.ok()) {
            CHECK(response.value().opcode == 0x342AU);
            CHECK(response.value().payload[6] == 0x45U);
            CHECK(response.value().payload[7] == 0x02U);
        }
    }

    CHECK(!handler.Handle(Frame{kItemDbRelocateRequest.wire, ByteVector(1U, 0U)}).ok());
    CHECK(!handler.Handle(Frame{0x0804U, {}}).ok());

    return FinishTests("TW2012CharacterItemDbHandlerTests");
}
