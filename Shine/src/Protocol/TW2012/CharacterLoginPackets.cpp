#include "Protocol/TW2012/CharacterLoginPackets.h"

#include <utility>

namespace Shine::Protocol::TW2012 {

Result<CharacterLoginRequest> ParseCharacterLoginRequest(ByteView payload) {
    if (payload.size() != 1) {
        return Result<CharacterLoginRequest>::Failure(
            "TW2012 CHAR_LOGIN_REQ payload must be exactly one slot byte");
    }
    return Result<CharacterLoginRequest>::Success(CharacterLoginRequest{payload[0]});
}

Result<ByteVector> EncodeCharacterLoginAck(
    const std::string& zoneIp,
    std::uint16_t zonePort) {
    if (zoneIp.empty() || zoneIp.size() > 16) {
        return Result<ByteVector>::Failure("TW2012 CHAR_LOGIN_ACK zone IP must be 1..16 bytes");
    }
    if (zonePort == 0) {
        return Result<ByteVector>::Failure("TW2012 CHAR_LOGIN_ACK zone port must be nonzero");
    }

    ByteVector payload;
    payload.reserve(18);
    for (const unsigned char ch : zoneIp) payload.push_back(static_cast<Byte>(ch));
    payload.insert(payload.end(), 16 - zoneIp.size(), 0);
    payload.push_back(static_cast<Byte>(zonePort & 0xFFU));
    payload.push_back(static_cast<Byte>((zonePort >> 8U) & 0xFFU));
    return Result<ByteVector>::Success(std::move(payload));
}

ByteVector EncodeCharacterLoginFailure(std::uint16_t error) {
    return ByteVector{
        static_cast<Byte>(error & 0xFFU),
        static_cast<Byte>((error >> 8U) & 0xFFU),
    };
}

}
