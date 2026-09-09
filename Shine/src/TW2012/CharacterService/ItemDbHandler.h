#pragma once

#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "TW2012/CharacterService/CharacterRepository.h"

namespace Shine::TW2012::CharacterService {

class ItemDbHandler {
public:
    explicit ItemDbHandler(ICharacterRepository& repository) noexcept;

    [[nodiscard]] Result<Protocol::Frame> Handle(const Protocol::Frame& frame);

private:
    ICharacterRepository& repository_;
};

}
