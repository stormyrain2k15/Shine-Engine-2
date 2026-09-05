#include "Protocol/TW2012/AvatarPackets.h"

#include <algorithm>
#include <limits>

namespace Shine::Protocol::TW2012 {
namespace {
constexpr std::size_t kCreatePayloadSize = 21;
constexpr std::size_t kAvatarRecordSize = 125;
constexpr std::size_t kAvatarNameWidth = 20;
constexpr std::size_t kMaxAvatars = 5;

void AppendU16(ByteVector& out, std::uint16_t value) {
    out.push_back(static_cast<Byte>(value & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
}

void AppendU32(ByteVector& out, std::uint32_t value) {
    out.push_back(static_cast<Byte>(value & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 24U) & 0xFFU));
}

void AppendI32(ByteVector& out, std::int32_t value) {
    AppendU32(out, static_cast<std::uint32_t>(value));
}

bool AppendFixed(ByteVector& out, const std::string& text, std::size_t width) {
    if (text.size() > width) return false;
    for (const unsigned char ch : text) out.push_back(static_cast<Byte>(ch));
    out.insert(out.end(), width - text.size(), 0);
    return true;
}

void AppendFF(ByteVector& out, std::size_t count) {
    out.insert(out.end(), count, 0xFF);
}

Result<ByteVector> EncodeAvatarRecord(const AvatarInformation& avatar) {
    if (avatar.charNo <= 0) return Result<ByteVector>::Failure("avatar character number must be positive");
    if (avatar.name.empty() || avatar.name.size() > kAvatarNameWidth) {
        return Result<ByteVector>::Failure("avatar name must be 1..20 bytes");
    }
    if (avatar.map.size() > 12 || avatar.loginZone.size() > 12) {
        return Result<ByteVector>::Failure("avatar map names must fit 12 bytes");
    }
    if (!IsKnownRace(avatar.race) || avatar.classId > 31 || avatar.gender > 1 ||
        !IsKnownHair(avatar.hair) || !IsKnownHairColor(avatar.hairColor) ||
        !IsKnownFace(avatar.face)) {
        return Result<ByteVector>::Failure(
            "avatar appearance contains unsupported TW2012 values: race=" +
            std::to_string(avatar.race) +
            " class=" + std::to_string(avatar.classId) +
            " gender=" + std::to_string(avatar.gender) +
            " hair=" + std::to_string(avatar.hair) +
            " hairColor=" + std::to_string(avatar.hairColor) +
            " face=" + std::to_string(avatar.face));
    }

    ByteVector out;
    out.reserve(kAvatarRecordSize);
    AppendI32(out, avatar.charNo);
    AppendFixed(out, avatar.name, kAvatarNameWidth);
    AppendU16(out, avatar.level);
    out.push_back(avatar.slot);
    AppendFixed(out, avatar.map, 12);
    out.push_back(0);
    AppendU32(out, 0);

    const auto look = static_cast<Byte>(
        (avatar.race & 0x03U) |
        ((avatar.classId & 0x1FU) << 2U) |
        ((avatar.gender & 0x01U) << 7U));
    out.push_back(look);
    out.push_back(avatar.hair);
    out.push_back(avatar.hairColor);
    out.push_back(avatar.face);

    for (int i = 0; i < 9; ++i) AppendU16(out, 0xFFFFU);
    AppendFF(out, 6);
    AppendU16(out, 0xFFFFU);
    AppendU16(out, 0xFFFFU);
    AppendFF(out, 2);
    AppendU16(out, 0xFFFFU);
    AppendU16(out, 0xFFFFU);
    AppendFF(out, 2);
    AppendU16(out, 0xFFFFU);
    AppendU16(out, 0xFFFFU);

    AppendFF(out, 3);
    AppendFF(out, 4);
    AppendFixed(out, avatar.loginZone, 12);
    AppendI32(out, avatar.x);
    AppendI32(out, avatar.y);
    AppendU32(out, 0x63DD45CAU);
    out.push_back(0);
    AppendU32(out, 100U);
    out.push_back(0);

    if (out.size() != kAvatarRecordSize) {
        return Result<ByteVector>::Failure("internal TW2012 avatar record size mismatch");
    }
    return Result<ByteVector>::Success(std::move(out));
}
}

bool IsCreateClass(std::uint8_t classId) noexcept {
    return classId == 1 || classId == 6 || classId == 11 || classId == 16 || classId == 21;
}

bool IsKnownRace(std::uint8_t race) noexcept {
    return race >= 1 && race <= 3;
}

bool IsKnownHair(std::uint8_t hair) noexcept {
    return hair <= 49;
}

bool IsKnownHairColor(std::uint8_t hairColor) noexcept {
    return hairColor <= 35;
}

bool IsKnownFace(std::uint8_t face) noexcept {
    return face <= 29;
}

Result<AvatarCreateRequest> ParseAvatarCreateRequest(ByteView payload) {
    if (payload.size() != kCreatePayloadSize) {
        return Result<AvatarCreateRequest>::Failure("TW2012 AVATAR_CREATE_REQ payload must be exactly 21 bytes");
    }

    AvatarCreateRequest request;
    request.slot = payload[0];

    const auto nameBegin = payload.begin() + 1;
    const auto nameEnd = nameBegin + 16;
    const auto nul = std::find(nameBegin, nameEnd, static_cast<Byte>(0));
    request.name.assign(nameBegin, nul);
    if (request.name.empty()) {
        return Result<AvatarCreateRequest>::Failure("TW2012 avatar name is empty");
    }

    const Byte packed = payload[17];
    request.race = static_cast<std::uint8_t>(packed & 0x03U);
    request.classId = static_cast<std::uint8_t>((packed >> 2U) & 0x1FU);
    request.gender = static_cast<std::uint8_t>((packed >> 7U) & 0x01U);
    request.hair = payload[18];
    request.hairColor = payload[19];
    request.face = payload[20];

    if (request.slot > 5) return Result<AvatarCreateRequest>::Failure("TW2012 avatar slot is outside 0..5");
    if (!IsKnownRace(request.race)) return Result<AvatarCreateRequest>::Failure("TW2012 avatar race is unknown");
    if (!IsCreateClass(request.classId)) return Result<AvatarCreateRequest>::Failure("TW2012 avatar class is not a creation class");
    if (!IsKnownHair(request.hair)) return Result<AvatarCreateRequest>::Failure("TW2012 avatar hair id is unknown");
    if (!IsKnownHairColor(request.hairColor)) return Result<AvatarCreateRequest>::Failure("TW2012 avatar hair color id is unknown");
    if (!IsKnownFace(request.face)) return Result<AvatarCreateRequest>::Failure("TW2012 avatar face id is unknown");

    return Result<AvatarCreateRequest>::Success(std::move(request));
}

Result<ByteVector> EncodeAvatarCreateSuccess(const AvatarInformation& avatar) {
    auto encoded = EncodeAvatarRecord(avatar);
    if (!encoded.ok()) return Result<ByteVector>::Failure(encoded.error());

    ByteVector out;
    out.reserve(1 + kAvatarRecordSize);
    out.push_back(1);
    auto record = std::move(encoded).value();
    out.insert(out.end(), record.begin(), record.end());
    return Result<ByteVector>::Success(std::move(out));
}

Result<ByteVector> EncodeAvatarCreateFailure(std::uint16_t error) {
    ByteVector out;
    out.reserve(2);
    AppendU16(out, error);
    return Result<ByteVector>::Success(std::move(out));
}

Result<ByteVector> EncodeAvatarList(
    std::uint16_t randomId,
    std::span<const AvatarInformation> avatars) {
    if (avatars.size() > kMaxAvatars) {
        return Result<ByteVector>::Failure("TW2012 avatar roster exceeds five entries");
    }

    ByteVector out;
    out.reserve(3 + avatars.size() * kAvatarRecordSize);
    AppendU16(out, randomId);
    out.push_back(static_cast<Byte>(avatars.size()));
    for (const auto& avatar : avatars) {
        auto encoded = EncodeAvatarRecord(avatar);
        if (!encoded.ok()) return Result<ByteVector>::Failure(encoded.error());
        auto record = std::move(encoded).value();
        out.insert(out.end(), record.begin(), record.end());
    }
    return Result<ByteVector>::Success(std::move(out));
}

}
