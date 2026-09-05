#pragma once

#include "Protocol/Frame.h"
#include "TW2012/CharacterService/CharacterRepository.h"

namespace Shine::TW2012::CharacterService {

class AvatarCreateHandler {
public:
    explicit AvatarCreateHandler(ICharacterRepository& repository) noexcept;

    [[nodiscard]] Result<Protocol::Frame> Handle(const Protocol::Frame& frame);

private:
    ICharacterRepository& repository_;
};

}
