#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/BK2006/AvatarPackets.h"
#include "Protocol/Shine2005/AvatarPackets.h"
#include "Protocol/Shine2005/LoginPackets.h"
#include "Protocol/TAW2009/AvatarPackets.h"
#include "Protocol/TAW2009/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "TW2012/WorldManager/Config.h"

#include <cstdint>

namespace Shine::TW2012::WorldManager {

[[nodiscard]] constexpr std::uint16_t LoginWorldRequestOpcode(ClientProfile profile) noexcept {
    if (profile == ClientProfile::Shine2005) {
        return Protocol::Shine2005::kLoginWorldRequestWire;
    }
    if (profile == ClientProfile::TAW2009) {
        return Protocol::TAW2009::kLoginWorldRequestWire;
    }
    return Protocol::TW2012::kLoginWorldRequest.wire;
}

[[nodiscard]] constexpr std::uint16_t LoginWorldAckOpcode(ClientProfile profile) noexcept {
    if (profile == ClientProfile::Shine2005) {
        return Protocol::Shine2005::kLoginWorldAckWire;
    }
    if (profile == ClientProfile::TAW2009) {
        return Protocol::TAW2009::kLoginWorldAckWire;
    }
    return Protocol::TW2012::kLoginWorldAck.wire;
}

[[nodiscard]] constexpr bool IsLoginWorldRequest(
    ClientProfile profile,
    std::uint16_t opcode) noexcept {
    return opcode == LoginWorldRequestOpcode(profile);
}

[[nodiscard]] inline Result<ByteVector> AdaptRosterForClient(
    ClientProfile profile,
    ByteView internalRoster) {
    switch (profile) {
    case ClientProfile::TW2012:
        return Result<ByteVector>::Success(
            ByteVector(internalRoster.begin(), internalRoster.end()));
    case ClientProfile::TAW2009:
        return Protocol::TAW2009::ConvertAvatarListFromTW2012(internalRoster);
    case ClientProfile::BrightKingdom2006:
        return Protocol::BK2006::ConvertAvatarListFromTW2012(internalRoster);
    case ClientProfile::Shine2005:
        return Protocol::Shine2005::ConvertAvatarListFromTW2012(internalRoster);
    }
    return Result<ByteVector>::Failure("unknown WorldManager client profile");
}

}
