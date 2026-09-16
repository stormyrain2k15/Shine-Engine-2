#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/BK2006/LoginPackets.h"
#include "Protocol/TAW2009/LoginPackets.h"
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

void AppendU32LE(ByteVector& out, std::uint32_t value) {
    out.push_back(static_cast<Byte>(value & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 24U) & 0xFFU));
}

std::uint16_t ReadU16LE(ByteView input, std::size_t offset) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(input[offset]) |
        (static_cast<std::uint16_t>(input[offset + 1]) << 8U));
}

std::uint32_t ReadU32LE(ByteView input, std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(input[offset]) |
           (static_cast<std::uint32_t>(input[offset + 1]) << 8U) |
           (static_cast<std::uint32_t>(input[offset + 2]) << 16U) |
           (static_cast<std::uint32_t>(input[offset + 3]) << 24U);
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

Result<LoginWorldRequest> ParseLoginWorldRequest(ByteView payload) {
    if (payload.size() == Protocol::BK2006::kLoginWorldPayloadSize) {
        auto legacy = Protocol::BK2006::ParseLoginWorldRequest(payload);
        if (!legacy.ok()) return Result<LoginWorldRequest>::Failure(legacy.error());

        LoginWorldRequest request;
        request.wireForm = LoginWorldWireForm::BK2006CompactSlot;
        std::copy(
            legacy.value().userId.begin(),
            legacy.value().userId.end(),
            request.userId.begin());
        request.transferSlot = legacy.value().transferSlot;
        return Result<LoginWorldRequest>::Success(request);
    }

    if (payload.size() == Protocol::TAW2009::kLoginWorldPayloadSize) {
        auto taw = Protocol::TAW2009::ParseLoginWorldRequest(payload);
        if (!taw.ok()) return Result<LoginWorldRequest>::Failure(taw.error());

        LoginWorldRequest request;
        request.wireForm = LoginWorldWireForm::TAW2009Validation;
        std::copy(taw.value().userId.begin(), taw.value().userId.end(), request.userId.begin());
        request.transferSlot = taw.value().validation;
        return Result<LoginWorldRequest>::Success(request);
    }

    if (payload.size() != kLoginWorldPayloadSize) {
        return Result<LoginWorldRequest>::Failure(
            "LOGINWORLD payload must be TW2012 82 bytes, TAW2009 20 bytes, or BK2006 18 bytes");
    }

    LoginWorldRequest request;
    request.wireForm = LoginWorldWireForm::TW2012FullValidation;
    std::copy_n(payload.begin(), request.userId.size(), request.userId.begin());
    std::copy_n(
        payload.begin() + static_cast<std::ptrdiff_t>(request.userId.size()),
        request.validation.size(),
        request.validation.begin());
    return Result<LoginWorldRequest>::Success(request);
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

std::array<Byte, kWillLoginUserIdWidth> PackLoginUserId(std::string_view userId) {
    std::array<Byte, kWillLoginUserIdWidth> packed{};
    const auto count = std::min(userId.size(), packed.size());
    for (std::size_t i = 0; i < count; ++i) {
        packed[i] = static_cast<Byte>(static_cast<unsigned char>(userId[i]));
    }
    return packed;
}

std::uint16_t NextMsvcRand15(std::uint32_t& state) noexcept {
    state = state * 214013U + 2531011U;
    return static_cast<std::uint16_t>((state >> 16U) & 0x7FFFU);
}

std::array<Byte, kWillLoginValidationWidth> GenerateTransferValidation(
    std::uint16_t slot,
    std::uint32_t& randState) {
    std::array<Byte, kWillLoginValidationWidth> validation{};
    std::uint16_t fold = slot;
    for (std::size_t i = 0; i < 31; ++i) {
        const auto word = NextMsvcRand15(randState);
        fold ^= word;
        validation[i * 2] = static_cast<Byte>(word & 0xFFU);
        validation[i * 2 + 1] = static_cast<Byte>((word >> 8U) & 0xFFU);
    }
    validation[62] = static_cast<Byte>(fold & 0xFFU);
    validation[63] = static_cast<Byte>((fold >> 8U) & 0xFFU);
    return validation;
}

std::uint16_t FoldTransferValidation(ByteView validation) noexcept {
    if (validation.size() != kWillLoginValidationWidth) return 0xFFFFU;
    std::uint16_t fold = 0;
    for (std::size_t offset = 0; offset < validation.size(); offset += 2) {
        fold ^= ReadU16LE(validation, offset);
    }
    return fold;
}

ByteVector EncodeWillLoginRequest(const WillLoginRequest& request) {
    ByteVector payload;
    payload.reserve(kWillLoginRequestPayloadSize);
    AppendU16LE(payload, request.clientHandle);
    payload.push_back(request.worldId);
    AppendU32LE(payload, request.userNo);
    payload.insert(payload.end(), request.userId.begin(), request.userId.end());
    payload.insert(payload.end(), request.validation.begin(), request.validation.end());
    return payload;
}

Result<WillLoginRequest> DecodeWillLoginRequest(ByteView payload) {
    if (payload.size() != kWillLoginRequestPayloadSize) {
        return Result<WillLoginRequest>::Failure("TW WILLLOGIN payload must be exactly 89 bytes");
    }

    WillLoginRequest request;
    request.clientHandle = ReadU16LE(payload, 0);
    request.worldId = payload[2];
    request.userNo = ReadU32LE(payload, 3);
    std::copy_n(payload.begin() + 7, request.userId.size(), request.userId.begin());
    std::copy_n(payload.begin() + 25, request.validation.size(), request.validation.begin());
    return Result<WillLoginRequest>::Success(request);
}

ByteVector EncodeWillLoginAck(const WillLoginRequest& request, bool ok) {
    auto payload = EncodeWillLoginRequest(request);
    payload.push_back(ok ? 1U : 0U);
    return payload;
}

Result<WillLoginAck> DecodeWillLoginAck(ByteView payload) {
    if (payload.size() != kWillLoginAckPayloadSize) {
        return Result<WillLoginAck>::Failure("TW WILLLOGIN_ACK payload must be exactly 90 bytes");
    }
    auto request = DecodeWillLoginRequest(payload.first(kWillLoginRequestPayloadSize));
    if (!request.ok()) return Result<WillLoginAck>::Failure(request.error());
    return Result<WillLoginAck>::Success(WillLoginAck{
        .request = request.value(),
        .ok = payload[kWillLoginRequestPayloadSize] != 0,
    });
}

}
