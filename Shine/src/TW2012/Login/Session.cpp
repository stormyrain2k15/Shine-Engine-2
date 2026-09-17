#include "TW2012/Login/Session.h"

#include "Protocol/Ara2016/LoginPackets.h"
#include "Protocol/BK2006/LoginPackets.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/Shine2005/LoginPackets.h"
#include "Protocol/TAW2009/LoginPackets.h"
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

    const bool isShine2005Login =
        !authenticated_ &&
        frame.opcode == Protocol::Shine2005::kLoginRequestWire &&
        frame.payload.size() == Protocol::Shine2005::kLoginPayloadSize;
    const bool isTAW2009Login =
        !authenticated_ &&
        frame.opcode == Protocol::TAW2009::kLoginRequestWire &&
        frame.payload.size() == Protocol::TAW2009::kLoginPayloadSize;
    const bool isLoginRequest =
        frame.opcode == kTwLoginRequest.wire ||
        frame.opcode == Protocol::BK2006::kLoginRequestWire ||
        isShine2005Login ||
        isTAW2009Login;

    Log(FormatClientRequestTrace(frame));
    Log(FormatClientPayloadTrace(frame, isLoginRequest));

    if (!connected_) {
        CloseProtocol("packet received before connection initialization");
        return;
    }

    if (frame.opcode == Protocol::Ara2016::kClientVersionCheckWire) {
        HandleAra2016VersionCheck(frame);
        return;
    }
    if (clientGeneration_ == ClientGeneration::Ara2016 &&
        frame.opcode == Protocol::Ara2016::kRegionalLoginRequestWire) {
        CaptureAra2016RegionalLogin(frame);
        return;
    }
    if (clientGeneration_ == ClientGeneration::Ara2016 &&
        frame.opcode == Protocol::Ara2016::kXTrapRequestWire) {
        const auto parsed = Protocol::Ara2016::ParseXTrapRequest(frame.payload);
        if (!parsed.ok()) {
            CloseProtocol("malformed Ara 2016 XTrap request");
            return;
        }
        if (SendFrame(
                Protocol::Ara2016::kXTrapAckWire,
                Protocol::Ara2016::EncodeXTrapAck())) {
            Log("Ara 2016 XTrap request acknowledged key_bytes=" +
                std::to_string(parsed.value().clientKeyLength));
        }
        return;
    }
    if (frame.opcode == kVersionRequest.wire) {
        if (SendFrame(kVersionAllowedAck.wire, EncodeAllowed(true))) Log("version accepted");
        return;
    }
    if (isShine2005Login) {
        HandleLogin(frame);
        return;
    }
    if (frame.opcode == kXTrapRequest.wire) {
        if (SendFrame(kXTrapAck.wire, EncodeAllowed(true))) Log("XTrap request acknowledged");
        return;
    }
    if (isLoginRequest) {
        HandleLogin(frame);
        return;
    }
    if (frame.opcode == kWorldSelectRequest.wire ||
        (clientGeneration_ == ClientGeneration::Shine2005 &&
         frame.opcode == Protocol::Shine2005::kWorldSelectRequestWire)) {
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

void Session::HandleAra2016VersionCheck(const Protocol::Frame& frame) {
    const auto parsed = Protocol::Ara2016::ParseVersionCheckRequest(frame.payload);
    if (!parsed.ok()) {
        CloseProtocol("malformed Ara 2016 client version payload");
        return;
    }

    const std::string expected(Protocol::Ara2016::kExpectedBuildStamp);
    if (parsed.value().buildStamp != expected) {
        CloseProtocol("Ara 2016 build stamp mismatch: " + parsed.value().buildStamp);
        return;
    }

    clientGeneration_ = ClientGeneration::Ara2016;
    if (SendFrame(
            Protocol::Ara2016::kClientRightVersionAckWire,
            Protocol::Ara2016::EncodeRightVersionAck())) {
        Log("Ara 2016 build accepted version=" + expected);
    }
}

void Session::CaptureAra2016RegionalLogin(const Protocol::Frame& frame) {
    const auto parsed = Protocol::Ara2016::ParseUsLoginRequest(frame.payload);
    if (!parsed.ok()) {
        CloseProtocol("malformed Ara 2016 US login payload");
        return;
    }

    const auto& request = parsed.value();
    const auto authField = Protocol::Ara2016::IsLowerHexMd5(request.passwordField)
        ? "md5"
        : "provider";
    Log("ARA2016 US LOGIN decoded user=" + request.userName +
        " spawnapps=" + request.spawnApps +
        " auth_field=" + authField);

    TwLoginIdentity identity;
    identity.username = request.userName;
    identity.serial = request.passwordField;
    const auto result = accounts_.AuthenticateAra(identity);

    if (result.status == AuthStatus::Accepted) {
        const auto liveWorlds = worlds_.snapshot();
        auto payload = EncodeWorldListPayload(liveWorlds);
        if (!payload.ok()) {
            CloseProtocol("configured Ara 2016 world list cannot be encoded");
            return;
        }

        if (SendFrame(kLoginAck.wire, std::move(payload).value())) {
            accountId_ = result.accountId;
            authenticatedUserId_ = request.userName;
            authenticatedSpawnApps_ = request.spawnApps;
            authenticated_ = true;
            Log("Ara 2016 regional authentication accepted account=" +
                std::to_string(accountId_));
            Log("Ara 2016 world list sent count=" + std::to_string(liveWorlds.size()));
        }
        return;
    }

    std::uint16_t nativeError = 0x0045;
    switch (result.status) {
        case AuthStatus::Rejected:
        case AuthStatus::BackendUnavailable:
            nativeError = 0x0045;
            break;
        case AuthStatus::Blocked:
            nativeError = 0x0047;
            break;
        case AuthStatus::LoginDisabled:
            nativeError = 0x0048;
            break;
        case AuthStatus::Accepted:
            break;
    }

    authenticated_ = false;
    accountId_ = 0;
    authenticatedUserId_.clear();
    authenticatedSpawnApps_.clear();
    ByteVector failurePayload{
        static_cast<Byte>(nativeError & 0xFF),
        static_cast<Byte>((nativeError >> 8) & 0xFF),
    };
    if (SendFrame(kLoginFailAck.wire, std::move(failurePayload))) {
        std::ostringstream text;
        text << "Ara 2016 regional authentication rejected code=0x"
             << std::hex << std::uppercase << nativeError;
        Log(text.str());
    }
}

void Session::HandleLogin(const Protocol::Frame& frame) {
    TwLoginIdentity identity;

    if (frame.opcode == Protocol::Shine2005::kLoginRequestWire &&
        frame.payload.size() == Protocol::Shine2005::kLoginPayloadSize) {
        auto parsed = Protocol::Shine2005::ParseLoginRequest(frame.payload);
        if (!parsed.ok()) {
            CloseProtocol("malformed Shine 2005 login payload");
            return;
        }
        clientGeneration_ = ClientGeneration::Shine2005;
        identity.username = parsed.value().username;
        identity.serial = parsed.value().password;
        Log("Shine 2005 login request user=" + identity.username);
    } else if (frame.opcode == Protocol::TAW2009::kLoginRequestWire &&
               frame.payload.size() == Protocol::TAW2009::kLoginPayloadSize) {
        auto parsed = Protocol::TAW2009::ParseLoginRequest(frame.payload);
        if (!parsed.ok()) {
            CloseProtocol("malformed TAW 2009 login payload");
            return;
        }
        clientGeneration_ = ClientGeneration::TAW2009;
        identity.username = parsed.value().username;
        identity.serial = parsed.value().password;
        Log("TAW 2009 login request user=" + identity.username);
    } else if (frame.opcode == Protocol::BK2006::kLoginRequestWire) {
        auto parsed = Protocol::BK2006::ParseLoginRequest(frame.payload);
        if (!parsed.ok()) {
            CloseProtocol("malformed Shine V2 2006 login payload");
            return;
        }
        clientGeneration_ = ClientGeneration::BrightKingdom2006;
        identity.username = parsed.value().username;
        identity.serial = parsed.value().password;
        Log("Shine V2 2006 login request user=" + identity.username);
    } else {
        auto parsed = ParseLoginRequest(frame.payload);
        if (!parsed.ok()) {
            CloseProtocol("malformed TW2012 login payload");
            return;
        }
        clientGeneration_ = ClientGeneration::TW2012;
        identity = parsed.value();
        Log("TW2012 login request user=" + identity.username);
    }

    identity.username = "test";
    identity.serial = "test";

    const auto result = accounts_.Authenticate(identity);

    if (result.status == AuthStatus::Accepted) {
        const auto liveWorlds = worlds_.snapshot();
        auto worldListPayload = EncodeWorldListPayload(liveWorlds);
        if (!worldListPayload.ok()) {
            CloseProtocol("configured world list cannot be encoded");
            return;
        }

        ByteVector payload = std::move(worldListPayload).value();
        if (clientGeneration_ == ClientGeneration::TAW2009) {
            auto tawPayload = Protocol::TAW2009::EncodeLoginAck(identity.username, payload);
            if (!tawPayload.ok()) {
                CloseProtocol("TAW 2009 login ACK cannot be encoded");
                return;
            }
            payload = std::move(tawPayload).value();
        }

        const auto ackOpcode = clientGeneration_ == ClientGeneration::Shine2005
            ? Protocol::Shine2005::kLoginAckWire
            : kLoginAck.wire;
        if (SendFrame(ackOpcode, std::move(payload))) {
            accountId_ = result.accountId;
            authenticatedUserId_ = identity.username;
            authenticatedSpawnApps_.clear();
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
    authenticatedUserId_.clear();
    authenticatedSpawnApps_.clear();
    const auto failureOpcode = clientGeneration_ == ClientGeneration::Shine2005
        ? Protocol::Shine2005::kLoginFailAckWire
        : kLoginFailAck.wire;
    if (SendFrame(failureOpcode, EncodeLoginError(error))) Log("authentication rejected");
}

void Session::HandleWorldSelect(const Protocol::Frame& frame) {
    if (!authenticated_) {
        CloseProtocol("world selection before authentication");
        return;
    }
    if (frame.payload.size() != 1) {
        CloseProtocol("malformed world selection payload");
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

    const auto validation = clientGeneration_ == ClientGeneration::Ara2016
        ? transfers_->PrepareAraTransfer(
              worldId,
              clientHandle_,
              accountId_,
              authenticatedUserId_,
              authenticatedSpawnApps_)
        : transfers_->PrepareTransfer(
              worldId,
              clientHandle_,
              accountId_,
              authenticatedUserId_);
    if (!validation || validation->size() != kWillLoginValidationWidth) {
        CloseProtocol("failed to prepare native world transfer");
        return;
    }

    if (clientGeneration_ == ClientGeneration::Shine2005) {
        auto payload = Protocol::Shine2005::EncodeWorldSelectAck(
            static_cast<Byte>(endpoint->status),
            endpoint->host,
            endpoint->playerPort,
            clientHandle_);
        if (!payload.ok()) {
            CloseProtocol("Shine 2005 world endpoint cannot be encoded");
            return;
        }
        if (SendFrame(Protocol::Shine2005::kWorldSelectAckWire, std::move(payload).value())) {
            Log("Shine 2005 world selected id=" + std::to_string(worldId) +
                " transfer=" + endpoint->host + ':' + std::to_string(endpoint->playerPort) +
                " handle=" + std::to_string(clientHandle_));
        }
        return;
    }

    if (clientGeneration_ == ClientGeneration::TAW2009) {
        const auto validationSlot = FoldTransferValidation(*validation);
        if (validationSlot >= kWorldTransferSlotCount) {
            CloseProtocol("TAW 2009 world validation slot is out of range");
            return;
        }
        auto payload = Protocol::TAW2009::EncodeWorldSelectAck(
            static_cast<Byte>(endpoint->status),
            endpoint->host,
            endpoint->playerPort,
            validationSlot);
        if (!payload.ok()) {
            CloseProtocol("TAW 2009 world endpoint cannot be encoded");
            return;
        }
        if (SendFrame(Protocol::TAW2009::kWorldSelectAckWire, std::move(payload).value())) {
            Log("TAW 2009 world selected id=" + std::to_string(worldId) +
                " transfer=" + endpoint->host + ':' + std::to_string(endpoint->playerPort) +
                " validation=" + std::to_string(validationSlot));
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
