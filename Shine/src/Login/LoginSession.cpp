#include "Login/LoginSession.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"

#include <iomanip>
#include <sstream>
#include <utility>

namespace Shine::Login {
using namespace Protocol::TW2012;

LoginSession::LoginSession(Net::IConnection& connection,
                           IAccountRepository& accounts,
                           const WorldDirectory& worlds,
                           SeedProvider seedProvider,
                           DiagnosticSink diagnostics)
    : connection_(connection), accounts_(accounts), worlds_(worlds),
      seedProvider_(std::move(seedProvider)), diagnostics_(std::move(diagnostics)) {}

void LoginSession::OnConnected() {
    if (state_ != LoginSessionState::Connected) {
        RejectProtocol("duplicate OnConnected");
        return;
    }

    const std::uint16_t xorPosition = seedProvider_ ? seedProvider_() : 0;
    auto payload = EncodeSeedPosition(xorPosition);
    if (!payload.ok()) {
        RejectProtocol("seed provider returned an invalid TW XOR position");
        return;
    }

    if (SendFrame(kSeedAck.wire, std::move(payload).value())) {
        state_ = LoginSessionState::SeedSent;
        Log("seed sent");
    }
}

void LoginSession::OnFrame(const Protocol::Frame& frame) {
    if (state_ == LoginSessionState::Closed) return;

    if (frame.opcode == kVersionRequest.wire) { HandleVersion(); return; }
    if (frame.opcode == kXTrapRequest.wire) { HandleXTrap(); return; }
    if (frame.opcode == kTwLoginRequest.wire) { HandleLogin(frame); return; }
    if (frame.opcode == kWorldStatusRequest.wire) { HandleWorldStatus(); return; }

    std::ostringstream out;
    out << "unexpected opcode 0x" << std::hex << std::uppercase
        << static_cast<unsigned>(frame.opcode);
    RejectProtocol(out.str());
}

void LoginSession::HandleVersion() {
    if (state_ != LoginSessionState::SeedSent) {
        RejectProtocol("version request is out of order");
        return;
    }

    state_ = LoginSessionState::VersionAccepted;
    if (SendFrame(kVersionAllowedAck.wire, EncodeAllowed(true))) {
        state_ = LoginSessionState::AwaitingLogin;
        Log("version/startup accepted");
    }
}

void LoginSession::HandleXTrap() {
    // The working TW emulator exposes this as a stateless handler. Treat it
    // as a keepalive/legacy check once the seed handshake has happened,
    // including while the client is sitting on server select.
    if (state_ == LoginSessionState::Connected || state_ == LoginSessionState::Closed) {
        RejectProtocol("XTrap request arrived before the seed handshake");
        return;
    }

    if (SendFrame(kXTrapAck.wire, EncodeAllowed(true))) {
        Log("XTrap request acknowledged");
    }
}

void LoginSession::HandleLogin(const Protocol::Frame& frame) {
    if (state_ != LoginSessionState::AwaitingLogin) {
        RejectProtocol("TW login request is out of order");
        return;
    }

    auto parsed = ParseLoginRequest(frame.payload);
    if (!parsed.ok()) {
        RejectProtocol("malformed TW login payload");
        return;
    }

    const auto& identity = parsed.value();
    Log("TW login identity received for " + identity.username);
    const AuthResult result = accounts_.AuthenticateTwSession(identity);

    LoginError error = LoginError::InvalidIDOrPassword;
    switch (result.status) {
        case AuthStatus::Accepted: {
            accountId_ = result.accountId;
            state_ = LoginSessionState::Authenticated;
            auto worldPayload = EncodeWorldListPayload(worlds_.worlds());
            if (!worldPayload.ok()) {
                RejectProtocol("configured world list cannot be encoded for TW2012");
                return;
            }
            if (SendFrame(kLoginAck.wire, std::move(worldPayload).value())) {
                state_ = LoginSessionState::WorldListSent;
                Log("authentication accepted account=" + std::to_string(accountId_));
                Log("world list sent count=" + std::to_string(worlds_.worlds().size()));
            }
            return;
        }
        case AuthStatus::Rejected: error = LoginError::InvalidIDOrPassword; break;
        case AuthStatus::Blocked: error = LoginError::Blocked; break;
        case AuthStatus::LoginDisabled: error = LoginError::WorldServersDownForMaintenance; break;
        case AuthStatus::BackendUnavailable: error = LoginError::DatabaseError; break;
    }

    SendFrame(kLoginFailAck.wire, EncodeLoginError(error));
    Log("authentication rejected");
}

void LoginSession::HandleWorldStatus() {
    if (state_ != LoginSessionState::WorldListSent) {
        RejectProtocol("world-status request is out of order");
        return;
    }

    auto payload = EncodeWorldListPayload(worlds_.worlds());
    if (!payload.ok()) {
        RejectProtocol("configured world list cannot be encoded for TW2012");
        return;
    }
    if (SendFrame(kWorldStatusAck.wire, std::move(payload).value())) {
        Log("world status refreshed");
    }
}

bool LoginSession::SendFrame(std::uint16_t opcode, ByteVector payload) {
    auto encoded = Protocol::EncodeFrame(Protocol::Frame{opcode, std::move(payload)});
    if (!encoded.ok()) {
        RejectProtocol("failed to encode outbound TW frame");
        return false;
    }
    connection_.Send(encoded.value());
    return true;
}

void LoginSession::RejectProtocol(const std::string& reason) {
    if (state_ == LoginSessionState::Closed) return;
    Log("protocol reject: " + reason);
    state_ = LoginSessionState::Closed;
    connection_.Close();
}

void LoginSession::Log(const std::string& message) const {
    if (diagnostics_) diagnostics_(message);
}

}
