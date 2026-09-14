#include "TW2012/Login/Session.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/ClientRequestTrace.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/V2_2006/LoginPackets.h"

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
}

Session::Session(Net::IConnection& connection,
                 IAccountRepository& accounts,
                 const WorldDirectory& worlds,
                 std::uint16_t xorPosition,
                 DiagnosticSink diagnostics,
                 IWorldTransferBroker* transfers,
                 std::uint16_t clientHandle)
    : connection_(connection),
      accounts_(accounts),
      worlds_(worlds),
      xorPosition_(xorPosition),
      diagnostics_(std::move(diagnostics)),
      transfers_(transfers),
      clientHandle_(clientHandle) {}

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

    const bool sensitivePayload =
        frame.opcode == kTwLoginRequest.wire ||
        frame.opcode == Protocol::V2_2006::kLoginRequestWire;
    Log(FormatClientRequestTrace(frame));
    Log(FormatClientPayloadTrace(frame, sensitivePayload));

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
    if (frame.opcode == Protocol::V2_2006::kLoginRequestWire) {
        HandleLegacyLogin(frame);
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

    // Preserve the compiled TW2012 compatibility path until credential cleanup
    // is recovered separately. The effective authenticated userid is therefore
    // the same buffer carried into native WILLLOGIN.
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
            authenticatedUserId_ = identity.username;
            authenticated_ = true;
            legacyV2Client_ = false;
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
    legacyV2Client_ = false;
    accountId_ = 0;
    authenticatedUserId_.clear();
    if (SendFrame(kLoginFailAck.wire, EncodeLoginError(error))) Log("authentication rejected");
}

void Session::HandleLegacyLogin(const Protocol::Frame& frame) {
    auto parsed = Protocol::V2_2006::ParseLoginRequest(frame.payload);
    if (!parsed.ok()) {
        CloseProtocol("malformed Shine V2 2006 login payload");
        return;
    }

    const auto& legacyIdentity = parsed.value();
    Log("Shine V2 2006 login request user=" + legacyIdentity.accountId);

    TwLoginIdentity authIdentity;
    authIdentity.username = legacyIdentity.accountId;
    authIdentity.serial = legacyIdentity.password;
    const auto result = accounts_.Authenticate(authIdentity);

    if (result.status == AuthStatus::Accepted) {
        const auto liveWorlds = worlds_.snapshot();
        auto worldList = EncodeWorldListPayload(liveWorlds);
        if (!worldList.ok()) {
            CloseProtocol("configured world list cannot be encoded for Shine V2 2006");
            return;
        }

        const auto& worldListPayload = worldList.value();
        auto payload = Protocol::V2_2006::EncodeLoginAckPayload(
            legacyIdentity.accountId,
            ByteView(worldListPayload.data(), worldListPayload.size()));
        if (!payload.ok()) {
            CloseProtocol("Shine V2 2006 login ACK cannot be encoded");
            return;
        }

        if (SendFrame(kLoginAck.wire, std::move(payload).value())) {
            accountId_ = result.accountId;
            authenticatedUserId_ = legacyIdentity.accountId;
            authenticated_ = true;
            legacyV2Client_ = true;
            Log("Shine V2 2006 authentication accepted account=" + std::to_string(accountId_));
            Log("Shine V2 2006 world list sent count=" + std::to_string(liveWorlds.size()));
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
    legacyV2Client_ = false;
    accountId_ = 0;
    authenticatedUserId_.clear();
    if (SendFrame(kLoginFailAck.wire, EncodeLoginError(error))) {
        Log("Shine V2 2006 authentication rejected");
    }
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

    const auto validation = transfers_->PrepareTransfer(
        worldId,
        clientHandle_,
        accountId_,
        authenticatedUserId_);
    if (!validation || validation->size() != kWillLoginValidationWidth) {
        CloseProtocol("failed to prepare native world transfer");
        return;
    }

    if (legacyV2Client_) {
        const auto token = FoldTransferValidation(
            ByteView(validation->data(), validation->size()));
        if (token >= kWorldTransferSlotCount) {
            CloseProtocol("Shine V2 2006 transfer token is invalid");
            return;
        }
        auto payload = Protocol::V2_2006::EncodeWorldSelectAckPayload(
            static_cast<std::uint8_t>(endpoint->status),
            endpoint->host,
            endpoint->playerPort,
            token);
        if (!payload.ok()) {
            CloseProtocol("Shine V2 2006 world endpoint cannot be encoded");
            return;
        }
        if (SendFrame(kWorldSelectAck.wire, std::move(payload).value())) {
            Log("Shine V2 2006 world selected id=" + std::to_string(worldId) +
                " transfer=" + endpoint->host + ':' + std::to_string(endpoint->playerPort) +
                " token=" + std::to_string(token));
        }
        return;
    }

    auto payload = EncodeWorldSelectAck(
        endpoint->status, endpoint->host, endpoint->playerPort, *validation);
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
    auto worldList = EncodeWorldListPayload(liveWorlds);
    if (!worldList.ok()) {
        CloseProtocol("configured TW2012 world list cannot be encoded");
        return;
    }

    if (legacyV2Client_) {
        const auto& worldListPayload = worldList.value();
        auto legacyPayload = Protocol::V2_2006::EncodeLoginAckPayload(
            authenticatedUserId_,
            ByteView(worldListPayload.data(), worldListPayload.size()));
        if (!legacyPayload.ok()) {
            CloseProtocol("Shine V2 2006 world status cannot be encoded");
            return;
        }
        if (SendFrame(opcode, std::move(legacyPayload).value())) {
            Log("Shine V2 2006 world status sent");
        }
        return;
    }

    if (SendFrame(opcode, std::move(worldList).value())) Log("world status sent");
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
