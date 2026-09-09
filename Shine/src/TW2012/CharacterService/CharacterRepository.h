#pragma once

#include "Common/Result.h"
#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/CharacterDataPackets.h"

#include <cstdint>
#include <vector>

namespace Shine::TW2012::CharacterService {

enum class ItemRelocateStatus : std::uint8_t {
    Success,
    NotFound,
    OwnerMismatch,
    DatabaseFailure,
};

struct DurableItemRelocateRequest {
    std::uint64_t itemKey{};
    std::uint32_t ownerFrom{};
    std::uint32_t ownerTo{};
    std::uint16_t sourceLocation{};
    std::uint16_t destinationLocation{};
    std::uint16_t itemId{};
    std::uint32_t lot{};
};

class ICharacterRepository {
public:
    virtual ~ICharacterRepository() = default;

    virtual Result<std::vector<Protocol::TW2012::AvatarInformation>> List(
        std::uint32_t accountId) = 0;

    virtual std::int32_t Create(
        std::uint32_t accountId,
        std::uint8_t worldId,
        std::uint8_t adminLevel,
        const Protocol::TW2012::AvatarCreateRequest& request) = 0;

    virtual Result<Protocol::TW2012::CharacterStateData> LoadState(
        std::int32_t charNo) = 0;

    // Character is the durable item authority. The default keeps older test
    // repositories/source adapters build-compatible until they opt into the
    // persistence lane; production SQL overrides this method.
    virtual ItemRelocateStatus RelocateItem(const DurableItemRelocateRequest&) {
        return ItemRelocateStatus::DatabaseFailure;
    }
};

}
