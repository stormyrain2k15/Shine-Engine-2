#include "TW2012/Login/Session.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/ClientRequestTrace.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"

#include <iomanip>
#include <sstream>
#include <utility>

namespace Shine::TW2012::Login {
using namespace Protocol::TW2012;

namespace {
std::string HexBytes(const ByteVector& bytes) {
    std::ostringstream text;
    text << std::hex << std::uppercase << std::setfill('0');
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        if (index != 0) text << '-';
        text << std::setw(2) << static_cast<unsigned>(bytes[index]);
    }
    return text.str();
}

ByteVector MakeTransferGuid() {
    // Exact 32-ushort (64-byte) GUID emitted by the compiled TW2012 Login oracle.
    return ByteVector{
        0x8F,0x08,0x81,0x7B,0x59,0x63,0x7C,0x7A,0x02,0x57,0xD0,0x71,0xB3,0x0D,0xD1,0x3C,
        0x17,0x10,0x95,0x79,0x98,0x43,0xCC,0x00,0x6B,0x2B,0x0A,0x29,0x23,0x0B,0xA8,0x19,
        0x9B,0x3E,0x69,0x51,0x7C,0x7A,0x80,0x67,0xAA,0x01,0xB9,0x01,0x59,0x7F,0xC0,0x10,
        0xA3,0x72,0xE7,0x2B,0xC5,0x3F,0xDA,0x6F,0x7F,0x5C,0x18,0x20,0x21,0x78,0x3F,0x57};
}
}

Session::Session(Net::IConnection& connection,
                 IAccountRepository& accounts,
                 const WorldDirectory& worlds,
                 std::uint16_t xorPosition,
                 DiagnosticSink diagnostics,
                 IWorldTransferBroker* transfers)
    : connection_(connection),
      accounts_(accounts),
      worlds_(worlds),
      xorPosition_(xorPosition),
      diagnostics_(std::move(diagnostics)),
      transfers_(transfers) {}

void Session::OnConnected() {
    if (connected_ || closed_) {
        CloseProtocol("duplicate connection initialization");
        return;
    }

    auto payload = EncodeSeedPosition(xorPosition_);
    if (!payload.ok()) {
        CloseProtocol("invalid TW2012 XOR position");
        return;
    }

    connected_ = SendFrame(kSeedAck.wire, std::move(payload).value());
    if (connected_) Log("seed sent");
}

void Session::OnTransportBytesReceived(std::size_t bytes) {
    if (closed_) return;
    Log("transport rx bytes=" + std::to_string(bytes));
}

void Session::OnFrame(const Protocol::Frame& frame) {
    if (closed_) return;

    Log(FormatClientRequestTrace(frame));
    Log(FormatClientPayloadTrace(frame, frame.opcode == kTwLoginRequest.wire));

    if (!connected_) {
        CloseProtocol("packet received before connection initialization");
        return;
    }

    if (frame.opcode == kVersionRequest.wire) {
        if (SendFrame(kVersionAllowedAck.wire, EncodeAllowed(true))) Log("version accepted");
        return;
    }
    if (frame.opcode == kXTrapRequest.wire) {
        if (SendFrame(kXTrapAck.wire, EncodeAllowed(true))) Log("XTrap request acknowledged");
        return;
    }
    if (frame.opcode == kTwLoginRequest.wire) {
        HandleLogin(frame);
        return;
    }
    if (frame.opcode == kWorldSelectRequest.wire) {
        HandleWorldSelect(frame);
        return;
    }
    if (frame.opcode == kWorldStatusRequest.wire) {
        SendWorldList(kWorldStatusAck.wire);
        return;
    }

    std::ostringstream text;
    text << "unhandled TW2012 opcode 0x" << std::hex << std::uppercase
         << static_cast<unsigned>(frame.opcode);
    Log(text.str());
}

void Session::HandleLogin(const Protocol::Frame& frame) {
    auto parsed = ParseLoginRequest(frame.payload);
    if (!parsed.ok()) {
        CloseProtocol("malformed TW2012 login payload");
        return;
    }

    auto identity = parsed.value();
    Log("TW2012 login request user=" + identity.username);

    // The compiled TW2012 Login oracle logs the four fixed-width launcher fields,
    // then replaces the authentication username/password locals with test/test.
    identity.username = "test";
    identity.serial = "test";

    const auto result = accounts_.Authenticate(identity);

    if (result.status == AuthStatus::Accepted) {
        const auto liveWorlds = worlds_.snapshot();
        auto payload = EncodeWorldListPayload(liveWorlds);
        if (!payload.ok()) {
            CloseProtocol("configured TW2012 world list cannot be encoded");
            return;
        }
        if (SendFrame(kLoginAck.wire, std::move(payload).value())) {
            accountId_ = result.accountId;
            authenticated_ = true;
            Log("authentication accepted account=" + std::to_string(accountId_));
            Log("world list sent count=" + std::to_string(liveWorlds.size()));
        }
        return;
    }

    LoginError error = LoginError::InvalidIDOrPassword;
    switch (result.status) {
        case AuthStatus::Rejected:
            error = LoginError::InvalidIDOrPassword;
            break;
        case AuthStatus::Blocked:
            error = LoginError::Blocked;
            break;
        case AuthStatus::LoginDisabled:
            error = LoginError::WorldServersDownForMaintenance;
            break;
        case AuthStatus::BackendUnavailable:
            error = LoginError::DatabaseError;
            break;
        case AuthStatus::Accepted:
            break;
    }

    authenticated_ = false;
    accountId_ = 0;
    if (SendFrame(kLoginFailAck.wire, EncodeLoginError(error))) Log("authentication rejected");
}

void Session::HandleWorldSelect(const Protocol::Frame& frame) {
    if (!authenticated_) {
        CloseProtocol("world selection before authentication");
        return;
    }
    if (frame.payload.size() != 1) {
        CloseProtocol("malformed TW2012 world selection payload");
        return;
    }
    if (transfers_ == nullptr) {
        CloseProtocol("no live world manager for selection");
        return;
    }

    const auto worldId = frame.payload[0];
    const auto endpoint = transfers_->FindWorld(worldId);
    if (!endpoint) {
        CloseProtocol("selected world is not connected");
        return;
    }

    const auto guid = MakeTransferGuid();
    if (!transfers_->PrepareTransfer(worldId, accountId_, guid)) {
        CloseProtocol("failed to prepare world transfer");
        return;
    }

    auto payload = EncodeWorldSelectAck(
        endpoint->status, endpoint->host, endpoint->playerPort, guid);
    if (!payload.ok()) {
        CloseProtocol("live world endpoint cannot be encoded");
        return;
    }
    if (SendFrame(kWorldSelectAck.wire, std::move(payload).value())) {
        Log("world selected id=" + std::to_string(worldId) +
            " transfer=" + endpoint->host + ':' + std::to_string(endpoint->playerPort));
    }
}

void Session::SendWorldList(std::uint16_t opcode) {
    const auto liveWorlds = worlds_.snapshot();
    auto payload = EncodeWorldListPayload(liveWorlds);
    if (!payload.ok()) {
        CloseProtocol("configured TW2012 world list cannot be encoded");
        return;
    }
    if (SendFrame(opcode, std::move(payload).value())) Log("world status sent");
}

bool Session::SendFrame(std::uint16_t opcode, ByteVector payload) {
    auto encoded = Protocol::EncodeFrame(Protocol::Frame{opcode, std::move(payload)});
    if (!encoded.ok()) {
        CloseProtocol("failed to encode outbound TW2012 frame");
        return false;
    }
    if (opcode == kVersionAllowedAck.wire) {
        Log("version ACK tx=" + HexBytes(encoded.value()));
    }
    connection_.Send(encoded.value());
    return true;
}

void Session::CloseProtocol(const std::string& reason) {
    if (closed_) return;
    closed_ = true;
    Log("protocol close: " + reason);
    connection_.Close();
}

void Session::Log(const std::string& message) const {
    if (diagnostics_) diagnostics_(message);
}
}
