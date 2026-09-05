#include "TW2012/WorldManager/AvatarCreateBridge.h"

#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/S2SPackets.h"

#include <algorithm>
#include <string>

namespace Shine::TW2012::WorldManager {

Result<Protocol::Frame> BuildClientAvatarCreateResponse(
    const Protocol::Frame& characterResponse,
    std::uint16_t expectedSessionHandle,
    std::string_view expectedName) {
    using namespace Protocol::TW2012;

    if (characterResponse.opcode == kAvatarCreateDataFailAck.wire) {
        auto failure = DecodeAvatarCreateDataFailure(characterResponse.payload);
        if (!failure.ok()) return Result<Protocol::Frame>::Failure(failure.error());
        if (failure.value().sessionHandle != expectedSessionHandle) {
            return Result<Protocol::Frame>::Failure(
                "Character create failure session handle mismatch");
        }
        if (failure.value().name != expectedName) {
            return Result<Protocol::Frame>::Failure(
                "Character create failure name mismatch");
        }

        auto payload = EncodeAvatarCreateFailure(failure.value().error);
        if (!payload.ok()) return Result<Protocol::Frame>::Failure(payload.error());
        return Result<Protocol::Frame>::Success(Protocol::Frame{
            kAvatarCreateFailAck.wire,
            std::move(payload).value(),
        });
    }

    if (characterResponse.opcode == kAvatarCreateDataSuccessAck.wire) {
        auto info = ValidateAvatarCreateDataSuccess(characterResponse.payload);
        if (!info.ok()) return Result<Protocol::Frame>::Failure(info.error());
        if (info.value().sessionHandle != expectedSessionHandle) {
            return Result<Protocol::Frame>::Failure(
                "Character create success session handle mismatch");
        }

        const auto nameBegin = characterResponse.payload.begin() + 7;
        const auto nameEnd = nameBegin + 20;
        const auto nul = std::find(nameBegin, nameEnd, static_cast<Byte>(0));
        const std::string returnedName(nameBegin, nul);
        if (returnedName != expectedName) {
            return Result<Protocol::Frame>::Failure(
                "Character create success name mismatch");
        }

        ByteVector payload(
            characterResponse.payload.begin() + 2,
            characterResponse.payload.end());
        if (payload.size() != 126) {
            return Result<Protocol::Frame>::Failure(
                "Character create success client payload size mismatch");
        }
        return Result<Protocol::Frame>::Success(Protocol::Frame{
            kAvatarCreateSuccessAck.wire,
            std::move(payload),
        });
    }

    return Result<Protocol::Frame>::Failure(
        "unexpected Character create response opcode");
}

}
