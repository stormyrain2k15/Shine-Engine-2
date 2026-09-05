#include "Protocol/TW2012/ZonePackets.h"

#include "Protocol/TW2012/XorCipher.h"

#include <algorithm>

namespace Shine::Protocol::TW2012 {

Result<bool> ValidateZoneSeedRequest(ByteView payload) {
    if (!payload.empty()) {
        return Result<bool>::Failure("TW Zone SEED_REQ payload must be empty");
    }
    return Result<bool>::Success(true);
}

Result<ByteVector> EncodeZoneSeedAck(std::uint16_t xorPosition) {
    if (xorPosition >= XorCipher::kTableSize) {
        return Result<ByteVector>::Failure("TW Zone XOR position must be in range 0..498");
    }

    ByteVector payload;
    payload.reserve(2);
    payload.push_back(static_cast<Byte>(xorPosition & 0xFFU));
    payload.push_back(static_cast<Byte>((xorPosition >> 8U) & 0xFFU));
    return Result<ByteVector>::Success(std::move(payload));
}

Result<MapLoginRequest> ParseMapLoginRequest(ByteView payload) {
    if (payload.size() != kMapLoginRequestPayloadSize) {
        return Result<MapLoginRequest>::Failure(
            "TW2012 MAP_LOGIN_REQ payload must be exactly 978 bytes");
    }

    MapLoginRequest request;
    request.worldManagerHandle = static_cast<std::uint16_t>(payload[0]) |
        (static_cast<std::uint16_t>(payload[1]) << 8U);

    std::copy_n(
        payload.begin() + static_cast<std::ptrdiff_t>(kMapLoginCharacterIdOffset),
        kMapLoginCharacterIdSize,
        request.characterId.begin());

    std::size_t characterLength = 0;
    while (characterLength < request.characterId.size() &&
           request.characterId[characterLength] != 0) {
        ++characterLength;
    }
    request.characterIdText.assign(
        reinterpret_cast<const char*>(request.characterId.data()),
        characterLength);

    request.checksum.assign(
        payload.begin() + static_cast<std::ptrdiff_t>(kMapLoginChecksumOffset),
        payload.end());

    return Result<MapLoginRequest>::Success(std::move(request));
}

}
