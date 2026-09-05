#pragma once

#include "Common/Result.h"
#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/CharacterDataPackets.h"

#include <cstdint>
#include <vector>

namespace Shine::TW2012::CharacterService {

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
};

}
