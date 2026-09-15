#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/TW2012/Opcodes.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace Shine::Protocol::TW2012 {

inline constexpr std::size_t kUsernameWidth = 36;
inline constexpr std::size_t kSerialWidth = 36;
inline constexpr std::size_t kUidWidth = 20;
inline constexpr std::size_t kSidWidth = 8;
inline constexpr std::size_t kLoginPayloadSize =
    kUsernameWidth + kSerialWidth + kUidWidth + kSidWidth;
inline constexpr std::size_t kWorldNameWidth = 16;
inline constexpr std::size_t kWorldHostWidth = 16;
inline constexpr std::size_t kWorldTransferTokenWidth = 32;
inline constexpr std::size_t kWorldTransferFillerWidth = 32;
inline constexpr std::size_t kWorldTransferGuidWidth = 64;
inline constexpr std::size_t kLoginWorldPrefixWidth = 18;
inline constexpr std::size_t kLoginWorldPayloadSize =
    kLoginWorldPrefixWidth + kWorldTransferGuidWidth;
inline constexpr std::size_t kWorldSelectAckPayloadSize =
    1 + kWorldHostWidth + 2 + kWorldTransferGuidWidth;

// CN/TW2012 native Login -> WorldManager handoff.
inline constexpr OpcodeDef kWillLoginRequest = Define(0x030D); // wire 0x0C0D
inline constexpr OpcodeDef kWillLoginAck = Define(0x030E);     // wire 0x0C0E
inline constexpr std::size_t kWillLoginUserIdWidth = 18;
inline constexpr std::size_t kWillLoginValidationWidth = 64;
inline constexpr std::size_t kWillLoginRequestPayloadSize = 89;
inline constexpr std::size_t kWillLoginAckPayloadSize = 90;
inline constexpr std::size_t kWorldTransferSlotCount = 2048;

struct TwLoginIdentity {
    std::string username;
    std::string serial;
    std::string uid;
    std::string sid;
};

enum class WorldStatus : std::uint8_t {
    Offline = 0x00,
    Maintenance = 0x01,
    Empty = 0x02,
    Reserved = 0x03,
    UnknownError = 0x04,
    Full = 0x05,
    Low = 0x06,
    Medium = 0x09,
    High = 0x0A
};

struct WorldEntry {
    std::uint8_t id{};
    std::string name;
    WorldStatus status{WorldStatus::Offline};
};

enum class LoginError : std::uint16_t {
    UnknownError = 0x42,
    DatabaseError = 0x43,
    AuthFailed = 0x44,
    InvalidIDOrPassword = 0x45,
    DatabaseError2 = 0x46,
    Blocked = 0x47,
    WorldServersDownForMaintenance = 0x48,
    TimedOut = 0x49,
    LoginFailed = 0x4A,
    AcceptAgreement = 0x4B
};

enum class LoginWorldWireForm : std::uint8_t {
    TW2012FullValidation,
    BK2006CompactSlot,
};

struct LoginWorldRequest {
    LoginWorldWireForm wireForm{LoginWorldWireForm::TW2012FullValidation};
    std::array<Byte, kWillLoginUserIdWidth> userId{};
    std::array<Byte, kWillLoginValidationWidth> validation{};
    std::uint16_t transferSlot{};
};

struct WillLoginRequest {
    std::uint16_t clientHandle{};
    std::uint8_t worldId{};
    std::uint32_t userNo{};
    std::array<Byte, kWillLoginUserIdWidth> userId{};
    std::array<Byte, kWillLoginValidationWidth> validation{};
};

struct WillLoginAck {
    WillLoginRequest request;
    bool ok{};
};

[[nodiscard]] Result<TwLoginIdentity> ParseLoginRequest(ByteView payload);
[[nodiscard]] Result<LoginWorldRequest> ParseLoginWorldRequest(ByteView payload);
[[nodiscard]] Result<ByteVector> EncodeWorldListPayload(std::span<const WorldEntry> worlds);
[[nodiscard]] Result<ByteVector> EncodeWorldSelectAck(
    WorldStatus status,
    std::string_view host,
    std::uint16_t port,
    ByteView guid);
[[nodiscard]] Result<ByteVector> EncodeWorldSelectAck(
    WorldStatus status,
    std::string_view host,
    std::uint16_t port,
    std::string_view token);
[[nodiscard]] Result<ByteVector> EncodeSeedPosition(std::uint16_t xorPosition);
[[nodiscard]] ByteVector EncodeAllowed(bool allowed);
[[nodiscard]] ByteVector EncodeLoginError(LoginError error);

[[nodiscard]] std::array<Byte, kWillLoginUserIdWidth> PackLoginUserId(std::string_view userId);
[[nodiscard]] std::uint16_t NextMsvcRand15(std::uint32_t& state) noexcept;
[[nodiscard]] std::array<Byte, kWillLoginValidationWidth> GenerateTransferValidation(
    std::uint16_t slot,
    std::uint32_t& randState);
[[nodiscard]] std::uint16_t FoldTransferValidation(ByteView validation) noexcept;
[[nodiscard]] ByteVector EncodeWillLoginRequest(const WillLoginRequest& request);
[[nodiscard]] Result<WillLoginRequest> DecodeWillLoginRequest(ByteView payload);
[[nodiscard]] ByteVector EncodeWillLoginAck(const WillLoginRequest& request, bool ok);
[[nodiscard]] Result<WillLoginAck> DecodeWillLoginAck(ByteView payload);

}
