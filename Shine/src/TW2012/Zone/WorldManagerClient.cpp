#include "TW2012/Zone/WorldManagerClient.h"

#include "Net/TcpClient.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/S2SPackets.h"

#include <array>
#include <optional>
#include <sstream>

namespace Shine::TW2012::Zone {

WorldManagerClient::WorldManagerClient(const Config& config)
    : config_(config) {}

void WorldManagerClient::ResetLocked() {
    if (connection_) connection_->Close();
    connection_.reset();
    pending_.clear();
}

Result<bool> WorldManagerClient::SendFrameLocked(const Protocol::Frame& frame) {
    auto encoded = Protocol::EncodeFrame(frame);
    if (!encoded.ok()) return Result<bool>::Failure(encoded.error());
    if (!connection_ || !connection_->IsOpen()) {
        return Result<bool>::Failure("TW2012 Zone WMS socket is not connected");
    }
    connection_->Send(encoded.value());
    if (!connection_->IsOpen()) {
        return Result<bool>::Failure("TW2012 Zone WMS send closed the socket");
    }
    return Result<bool>::Success(true);
}

Result<Protocol::Frame> WorldManagerClient::ReceiveFrameLocked() {
    std::array<Byte, 4096> buffer{};
    for (;;) {
        const auto probe = Protocol::ProbeFrame(pending_);
        if (probe.status == Protocol::FrameProbeStatus::Invalid) {
            return Result<Protocol::Frame>::Failure("TW2012 Zone WMS frame rejected: " + probe.error);
        }
        if (probe.status == Protocol::FrameProbeStatus::Ready) {
            ByteVector raw(
                pending_.begin(),
                pending_.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
            pending_.erase(
                pending_.begin(),
                pending_.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
            auto frame = Protocol::DecodeFrame(raw);
            if (!frame.ok()) return Result<Protocol::Frame>::Failure(frame.error());
            return frame;
        }

        if (!connection_ || !connection_->IsOpen()) {
            return Result<Protocol::Frame>::Failure("TW2012 Zone WMS socket closed while receiving");
        }
        auto received = connection_->Receive(buffer);
        if (!received.ok()) return Result<Protocol::Frame>::Failure(received.error());
        if (received.value() == 0) {
            return Result<Protocol::Frame>::Failure("TW2012 Zone WMS peer disconnected");
        }
        pending_.insert(
            pending_.end(),
            buffer.begin(),
            buffer.begin() + static_cast<std::ptrdiff_t>(received.value()));
    }
}

Result<bool> WorldManagerClient::EnsureConnectedLocked() {
    using namespace Protocol::TW2012;

    if (connection_ && connection_->IsOpen()) return Result<bool>::Success(true);
    ResetLocked();

    auto connected = Net::ConnectTcp(config_.worldManagerHost, config_.worldManagerPort);
    if (!connected.ok()) {
        return Result<bool>::Failure("cannot connect TW2012 Zone to WMS: " + connected.error());
    }
    connection_ = std::move(connected).value();

    auto ready = ReceiveFrameLocked();
    if (!ready.ok() || ready.value().opcode != kS2SConnectionReady.wire || !ready.value().payload.empty()) {
        ResetLocked();
        return Result<bool>::Failure("TW2012 Zone WMS did not send a valid 0x0801 RDY");
    }

    S2SConnectionRequest request;
    request.echoData = 0;
    request.serverToId = 5;
    request.serverFromId = 6;
    request.serverFromWorldNum = config_.worldId;
    request.serverFromZoneNum = config_.zoneId;
    request.key = 11;
    auto sent = SendFrameLocked(Protocol::Frame{
        kS2SConnectionRequest.wire,
        EncodeS2SConnectionRequest(request)});
    if (!sent.ok()) {
        ResetLocked();
        return sent;
    }

    auto ack = ReceiveFrameLocked();
    if (!ack.ok() || ack.value().opcode != kS2SConnectionAck.wire ||
        ack.value().payload != EncodeS2SConnectionAck(0)) {
        ResetLocked();
        return Result<bool>::Failure("TW2012 Zone WMS did not send a valid 0x0803 ACK");
    }
    return Result<bool>::Success(true);
}

Result<CharacterTransferResult> WorldManagerClient::BeginCharacterTransfer(
    std::uint16_t playerHandle,
    const Protocol::TW2012::ZoneCharacterLoginKey& login) {
    using namespace Protocol::TW2012;
    std::scoped_lock lock(mutex_);

    auto connected = EnsureConnectedLocked();
    if (!connected.ok()) return Result<CharacterTransferResult>::Failure(connected.error());

    const ZoneRouteHeader initialRoute{
        .playerHandle = playerHandle,
        .registrationNumber = 0xFFFFFFFFU,
    };
    const auto loginBytes = EncodeZoneCharacterLoginKey(login);
    auto sent = SendFrameLocked(Protocol::Frame{
        kCharacterRegisterNumberRequest.wire,
        EncodeRoutedZonePayload(initialRoute, loginBytes)});
    if (!sent.ok()) {
        ResetLocked();
        return Result<CharacterTransferResult>::Failure(sent.error());
    }

    CharacterRegisterNumberAck registration;
    for (;;) {
        auto frame = ReceiveFrameLocked();
        if (!frame.ok()) {
            ResetLocked();
            return Result<CharacterTransferResult>::Failure(frame.error());
        }
        if (frame.value().opcode == kS2SHeartbeatRequest.wire) {
            if (!frame.value().payload.empty()) {
                return Result<CharacterTransferResult>::Failure("TW2012 Zone WMS heartbeat request had payload");
            }
            auto heartbeat = SendFrameLocked(Protocol::Frame{kS2SHeartbeatAck.wire, {}});
            if (!heartbeat.ok()) return Result<CharacterTransferResult>::Failure(heartbeat.error());
            continue;
        }
        if (frame.value().opcode == kS2SHeartbeatAck.wire) continue;
        if (frame.value().opcode != kCharacterRegisterNumberAck.wire) {
            std::ostringstream error;
            error << "TW2012 Zone WMS expected 0x104C, received 0x" << std::hex
                  << static_cast<unsigned>(frame.value().opcode);
            return Result<CharacterTransferResult>::Failure(error.str());
        }

        auto routed = DecodeRoutedZonePayload(frame.value().payload, kCharacterRegisterNumberAckSize);
        if (!routed.ok()) return Result<CharacterTransferResult>::Failure(routed.error());
        if (routed.value().route.playerHandle != playerHandle) {
            return Result<CharacterTransferResult>::Failure("TW2012 Zone WMS 0x104C player handle mismatch");
        }
        auto decoded = DecodeCharacterRegisterNumberAck(routed.value().body);
        if (!decoded.ok()) return Result<CharacterTransferResult>::Failure(decoded.error());
        if (decoded.value().login.characterId != login.characterId ||
            decoded.value().login.worldManagerHandle != login.worldManagerHandle) {
            return Result<CharacterTransferResult>::Failure("TW2012 Zone WMS 0x104C login key mismatch");
        }
        if (decoded.value().userRegistrationNumber == 0xFFFFFFFFU ||
            decoded.value().characterRegistrationNumber == 0xFFFFFFFFU) {
            return Result<CharacterTransferResult>::Failure("TW2012 Zone WMS returned invalid registration number");
        }
        registration = decoded.value();
        break;
    }

    const ZoneRouteHeader characterRoute{
        .playerHandle = playerHandle,
        .registrationNumber = registration.characterRegistrationNumber,
    };
    sent = SendFrameLocked(Protocol::Frame{
        kZoneCharacterDataRequest.wire,
        EncodeRoutedZonePayload(characterRoute, loginBytes)});
    if (!sent.ok()) {
        ResetLocked();
        return Result<CharacterTransferResult>::Failure(sent.error());
    }

    std::optional<CharacterBaseData> base;
    std::optional<CharacterShapeData> shape;
    for (;;) {
        auto frame = ReceiveFrameLocked();
        if (!frame.ok()) {
            ResetLocked();
            return Result<CharacterTransferResult>::Failure(frame.error());
        }
        if (frame.value().opcode == kS2SHeartbeatRequest.wire) {
            if (!frame.value().payload.empty()) {
                return Result<CharacterTransferResult>::Failure("TW2012 Zone WMS heartbeat request had payload");
            }
            auto heartbeat = SendFrameLocked(Protocol::Frame{kS2SHeartbeatAck.wire, {}});
            if (!heartbeat.ok()) return Result<CharacterTransferResult>::Failure(heartbeat.error());
            continue;
        }
        if (frame.value().opcode == kS2SHeartbeatAck.wire) continue;

        if (frame.value().opcode == kZoneCharacterBaseCommand.wire) {
            auto routed = DecodeRoutedZonePayload(frame.value().payload, kCharacterBaseDataSize);
            if (!routed.ok()) return Result<CharacterTransferResult>::Failure(routed.error());
            if (routed.value().route.playerHandle != playerHandle ||
                routed.value().route.registrationNumber != registration.characterRegistrationNumber) {
                return Result<CharacterTransferResult>::Failure("TW2012 Zone WMS 0x101F route mismatch");
            }
            auto decoded = DecodeCharacterBaseData(routed.value().body);
            if (!decoded.ok()) return Result<CharacterTransferResult>::Failure(decoded.error());
            if (decoded.value().characterRegistrationNumber != registration.characterRegistrationNumber) {
                return Result<CharacterTransferResult>::Failure("TW2012 Zone WMS 0x101F charReg mismatch");
            }
            if (decoded.value().characterId != login.characterId) {
                return Result<CharacterTransferResult>::Failure("TW2012 Zone WMS 0x101F character ID mismatch");
            }
            base = decoded.value();
            continue;
        }

        if (frame.value().opcode == kZoneCharacterShapeCommand.wire) {
            auto routed = DecodeRoutedZonePayload(frame.value().payload, kCharacterShapeDataSize);
            if (!routed.ok()) return Result<CharacterTransferResult>::Failure(routed.error());
            if (routed.value().route.playerHandle != playerHandle ||
                routed.value().route.registrationNumber != registration.characterRegistrationNumber) {
                return Result<CharacterTransferResult>::Failure("TW2012 Zone WMS 0x1020 route mismatch");
            }
            auto decoded = DecodeCharacterShapeData(routed.value().body);
            if (!decoded.ok()) return Result<CharacterTransferResult>::Failure(decoded.error());
            shape = decoded.value();
            continue;
        }

        if (frame.value().opcode == kZoneCharacterDataAck.wire) {
            auto routed = DecodeRoutedZonePayload(frame.value().payload, 2);
            if (!routed.ok()) return Result<CharacterTransferResult>::Failure(routed.error());
            if (routed.value().route.playerHandle != playerHandle ||
                routed.value().route.registrationNumber != registration.characterRegistrationNumber) {
                return Result<CharacterTransferResult>::Failure("TW2012 Zone WMS 0x101D route mismatch");
            }
            auto decoded = DecodeZoneCharacterDataAck(routed.value().body);
            if (!decoded.ok()) return Result<CharacterTransferResult>::Failure(decoded.error());
            if (decoded.value() != login.worldManagerHandle) {
                return Result<CharacterTransferResult>::Failure("TW2012 Zone WMS 0x101D world-manager handle mismatch");
            }
            if (!base.has_value() || !shape.has_value()) {
                return Result<CharacterTransferResult>::Failure(
                    "TW2012 Zone WMS received 0x101D before required BASE/SHAPE");
            }

            CharacterTransferResult result;
            result.registration = registration;
            result.state.base = *base;
            result.state.shape = *shape;
            result.worldManagerHandle = decoded.value();
            return Result<CharacterTransferResult>::Success(result);
        }

        std::ostringstream error;
        error << "TW2012 Zone WMS unexpected character-state opcode 0x" << std::hex
              << static_cast<unsigned>(frame.value().opcode);
        return Result<CharacterTransferResult>::Failure(error.str());
    }
}

}
