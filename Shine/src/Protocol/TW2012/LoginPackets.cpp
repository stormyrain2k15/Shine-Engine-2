#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/XorCipher.h"

#include <algorithm>
#include <limits>

namespace Shine::Protocol::TW2012 {
namespace {

std::string ReadFixedAscii(ByteView payload, std::size_t offset, std::size_t width) {
    std::string value;
    value.reserve(width);
    for (std::size_t i = 0; i < width; ++i) {
        value.push_back(static_cast<char>(payload[offset + i]));
    }
    while (!value.empty() && value.back() == '\0') {
        value.pop_back();
    }
    return value;
}

bool IsAscii(std::string_view value) noexcept {
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return ch <= 0x7FU;
    });
}

void AppendU16LE(ByteVector& out, std::uint16_t value) {
    out.push_back(static_cast<Byte>(value & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
}

Result<ByteVector> EncodeWorldSelectPrefix(
    WorldStatus status,
    std::string_view host,
    std::uint16_t port) {
    if (host.empty() || host.size() > kWorldHostWidth) {
        return Result<ByteVector>::Failure("TW world transfer host must be 1..16 bytes");
    }
    if (!IsAscii(host)) {
        return Result<ByteVector>::Failure("TW world transfer host must be ASCII");
    }

    ByteVector payload;
    payload.reserve(kWorldSelectAckPayloadSize);
    payload.push_back(static_cast<Byte>(status));
    payload.insert(payload.end(), host.begin(), host.end());
    payload.insert(payload.end(), kWorldHostWidth - host.size(), 0);
    AppendU16LE(payload, port);
    return Result<ByteVector>::Success(std::move(payload));
}

}

Result<TwLoginIdentity> ParseLoginRequest(ByteView payload) {
    if (payload.size() != kLoginPayloadSize) {
        return Result<TwLoginIdentity>::Failure("TW login payload must be exactly 100 bytes");
    }

    TwLoginIdentity identity;
    std::size_t offset = 0;
    identity.username = ReadFixedAscii(payload, offset, kUsernameWidth);
    offset += kUsernameWidth;
    identity.serial = ReadFixedAscii(payload, offset, kSerialWidth);
    offset += kSerialWidth;
    identity.uid = ReadFixedAscii(payload, offset, kUidWidth);
    offset += kUidWidth;
    identity.sid = ReadFixedAscii(payload, offset, kSidWidth);

    return Result<TwLoginIdentity>::Success(std::move(identity));
}

Result<ByteVector> ParseLoginWorldRequest(ByteView payload) {
    if (payload.size() != kLoginWorldPayloadSize) {
        return Result<ByteVector>::Failure("TW LOGINWORLD payload must be exactly 82 bytes");
    }

    return Result<ByteVector>::Success(ByteVector(
        payload.begin() + static_cast<std::ptrdiff_t>(kLoginWorldPrefixWidth),
        payload.end()));
}

Result<ByteVector> EncodeWorldListPayload(std::span<const WorldEntry> worlds) {
    if (worlds.size() > std::numeric_limits<std::uint8_t>::max()) {
        return Result<ByteVector>::Failure("TW world list supports at most 255 worlds");
    }

    ByteVector payload;
    payload.reserve(1 + worlds.size() * (1 + kWorldNameWidth + 1));
    payload.push_back(static_cast<Byte>(worlds.size()));

    for (const auto& world : worlds) {
        if (world.name.size() > kWorldNameWidth) {
            return Result<ByteVector>::Failure("TW world name exceeds 16 bytes");
        }
        if (!IsAscii(world.name)) {
            return Result<ByteVector>::Failure("TW working-harness world names are ASCII");
        }

        payload.push_back(world.id);
        payload.insert(payload.end(), world.name.begin(), world.name.end());
        payload.insert(payload.end(), kWorldNameWidth - world.name.size(), 0);
        payload.push_back(static_cast<Byte>(world.status));
    }

    return Result<ByteVector>::Success(std::move(payload));
}

Result<ByteVector> EncodeWorldSelectAck(
    WorldStatus status,
    std::string_view host,
    std::uint16_t port,
    ByteView guid) {
    if (guid.size() != kWorldTransferGuidWidth) {
        return Result<ByteVector>::Failure("TW world transfer GUID must be exactly 64 bytes");
    }
    auto prefix = EncodeWorldSelectPrefix(status, host, port);
    if (!prefix.ok()) return prefix;
    auto payload = std::move(prefix).value();
    payload.insert(payload.end(), guid.begin(), guid.end());
    return Result<ByteVector>::Success(std::move(payload));
}

Result<ByteVector> EncodeWorldSelectAck(
    WorldStatus status,
    std::string_view host,
    std::uint16_t port,
    std::string_view token) {
    if (token.size() != kWorldTransferTokenWidth) {
        return Result<ByteVector>::Failure("TW world transfer token must be exactly 32 bytes");
    }
    if (!IsAscii(token)) {
        return Result<ByteVector>::Failure("TW world transfer token must be ASCII");
    }
    auto prefix = EncodeWorldSelectPrefix(status, host, port);
    if (!prefix.ok()) return prefix;
    auto payload = std::move(prefix).value();
    payload.insert(payload.end(), token.begin(), token.end());
    payload.insert(payload.end(), kWorldTransferFillerWidth, 0);
    return Result<ByteVector>::Success(std::move(payload));
}

Result<ByteVector> EncodeSeedPosition(std::uint16_t xorPosition) {
    if (xorPosition >= XorCipher::kTableSize) {
        return Result<ByteVector>::Failure("TW XOR position must be in range 0..498");
    }
    ByteVector payload;
    payload.reserve(2);
    AppendU16LE(payload, xorPosition);
    return Result<ByteVector>::Success(std::move(payload));
}

ByteVector EncodeAllowed(bool allowed) {
    ByteVector payload;
    payload.reserve(2);
    AppendU16LE(payload, allowed ? 1U : 0U);
    return payload;
}

ByteVector EncodeLoginError(LoginError error) {
    ByteVector payload;
    payload.reserve(2);
    AppendU16LE(payload, static_cast<std::uint16_t>(error));
    return payload;
}

}
