#include "TW2012/CharacterService/AvatarListHandler.h"

#include "Protocol/TW2012/AvatarPackets.h"
#include "Protocol/TW2012/S2SPackets.h"

namespace Shine::TW2012::CharacterService {

AvatarListHandler::AvatarListHandler(ICharacterRepository& repository) noexcept
    : repository_(repository) {}

Result<Protocol::Frame> AvatarListHandler::Handle(const Protocol::Frame& frame) {
    using namespace Protocol::TW2012;

    if (frame.opcode != kUserAvatarListRequest.wire) {
        return Result<Protocol::Frame>::Failure("expected NC_USER_AVATAR_LIST_REQ");
    }

    auto request = DecodeAvatarListRequest(frame.payload);
    if (!request.ok()) {
        return Result<Protocol::Frame>::Failure(request.error());
    }
    if (request.value().accountId == 0) {
        return Result<Protocol::Frame>::Failure("NC_USER_AVATAR_LIST_REQ account id must be nonzero");
    }

    auto roster = repository_.List(request.value().accountId);
    if (!roster.ok()) {
        return Result<Protocol::Frame>::Success(Protocol::Frame{
            kUserAvatarInfoAck.wire,
            EncodeAvatarInfoFailure(request.value().sessionHandle),
        });
    }

    auto payload = EncodeAvatarList(request.value().sessionHandle, roster.value());
    if (!payload.ok()) {
        return Result<Protocol::Frame>::Failure(payload.error());
    }

    return Result<Protocol::Frame>::Success(Protocol::Frame{
        kUserAvatarInfoAck.wire,
        std::move(payload).value(),
    });
}

}
