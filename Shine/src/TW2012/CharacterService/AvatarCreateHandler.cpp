#include "TW2012/CharacterService/AvatarCreateHandler.h"

#include "Protocol/TW2012/S2SPackets.h"

#include <algorithm>

namespace Shine::TW2012::CharacterService {

AvatarCreateHandler::AvatarCreateHandler(ICharacterRepository& repository) noexcept
    : repository_(repository) {}

Result<Protocol::Frame> AvatarCreateHandler::Handle(const Protocol::Frame& frame) {
    using namespace Protocol::TW2012;

    if (frame.opcode != kAvatarCreateDataRequest.wire) {
        return Result<Protocol::Frame>::Failure(
            "AvatarCreateHandler received the wrong opcode");
    }

    auto decoded = DecodeAvatarCreateDataRequest(frame.payload);
    if (!decoded.ok()) return Result<Protocol::Frame>::Failure(decoded.error());
    const auto& request = decoded.value();

    const auto charNo = repository_.Create(
        request.accountId,
        request.createWorld,
        request.adminLevel,
        request.clientData);
    if (charNo <= 0) {
        auto payload = EncodeAvatarCreateDataFailure(
            request.sessionHandle,
            request.clientData.name,
            CharacterCreateDatabaseError(charNo));
        if (!payload.ok()) return Result<Protocol::Frame>::Failure(payload.error());
        return Result<Protocol::Frame>::Success(Protocol::Frame{
            kAvatarCreateDataFailAck.wire,
            std::move(payload).value(),
        });
    }

    auto roster = repository_.List(request.accountId);
    if (!roster.ok()) {
        return Result<Protocol::Frame>::Failure(
            "post-create character roster failed: " + roster.error());
    }

    const auto created = std::find_if(
        roster.value().begin(),
        roster.value().end(),
        [&](const AvatarInformation& avatar) { return avatar.charNo == charNo; });
    if (created == roster.value().end()) {
        return Result<Protocol::Frame>::Failure(
            "created character is not visible in the character roster");
    }

    auto payload = EncodeAvatarCreateDataSuccess(request.sessionHandle, *created);
    if (!payload.ok()) return Result<Protocol::Frame>::Failure(payload.error());
    return Result<Protocol::Frame>::Success(Protocol::Frame{
        kAvatarCreateDataSuccessAck.wire,
        std::move(payload).value(),
    });
}

}
