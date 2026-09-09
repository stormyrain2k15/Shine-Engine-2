#include "TW2012/Zone/CharacterServiceClient.h"

#include "Net/TcpClient.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/Zone/CharacterServiceHandshake.h"

#include <array>
#include <cstddef>
#include <utility>

namespace Shine::TW2012::Zone {

CharacterServiceClient::CharacterServiceClient(const Config& config)
    : config_(config) {}

void CharacterServiceClient::ResetLocked() {
    if (connection_) connection_->Close();
    connection_.reset();
    pending_.clear();
}

Result<bool> CharacterServiceClient::SendFrameLocked(const Protocol::Frame& frame) {
    auto encoded = Protocol::EncodeFrame(frame);
    if (!encoded.ok()) return Result<bool>::Failure(encoded.error());
    if (!connection_ || !connection_->IsOpen()) {
        return Result<bool>::Failure("TW2012 Zone Character socket is not connected");
    }
    connection_->Send(encoded.value());
    if (!connection_->IsOpen()) {
        return Result<bool>::Failure("TW2012 Zone Character send closed the socket");
    }
    return Result<bool>::Success(true);
}

Result<Protocol::Frame> CharacterServiceClient::ReceiveFrameLocked() {
    std::array<Byte, 4096> buffer{};
    for (;;) {
        const auto probe = Protocol::ProbeFrame(pending_);
        if (probe.status == Protocol::FrameProbeStatus::Invalid) {
            return Result<Protocol::Frame>::Failure(
                "TW2012 Zone Character frame rejected: " + probe.error);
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
            return Result<Protocol::Frame>::Failure(
                "TW2012 Zone Character socket closed while receiving");
        }
        auto received = connection_->Receive(buffer);
        if (!received.ok()) return Result<Protocol::Frame>::Failure(received.error());
        if (received.value() == 0) {
            return Result<Protocol::Frame>::Failure(
                "TW2012 Zone Character peer disconnected");
        }
        pending_.insert(
            pending_.end(),
            buffer.begin(),
            buffer.begin() + static_cast<std::ptrdiff_t>(received.value()));
    }
}

Result<bool> CharacterServiceClient::EnsureConnectedLocked() {
    if (connection_ && connection_->IsOpen()) return Result<bool>::Success(true);
    ResetLocked();

    auto connected = Net::ConnectTcp(config_.characterHost, config_.characterPort);
    if (!connected.ok()) {
        return Result<bool>::Failure(
            "cannot connect TW2012 Zone to Character: " + connected.error());
    }
    connection_ = std::move(connected).value();

    CharacterServiceHandshake handshake(config_.worldId, config_.zoneId);
    while (!handshake.ready()) {
        auto frame = ReceiveFrameLocked();
        if (!frame.ok()) {
            const auto error = frame.error();
            ResetLocked();
            return Result<bool>::Failure(error);
        }

        auto response = handshake.OnFrame(frame.value());
        if (!response.ok()) {
            const auto error = response.error();
            ResetLocked();
            return Result<bool>::Failure(error);
        }
        if (!response.value().has_value()) continue;

        auto sent = SendFrameLocked(*response.value());
        if (!sent.ok()) {
            const auto error = sent.error();
            ResetLocked();
            return Result<bool>::Failure(error);
        }
    }

    return Result<bool>::Success(true);
}

Result<Protocol::TW2012::ItemDbRelocateReply> CharacterServiceClient::Relocate(
    const Protocol::TW2012::ItemDbRelocateRequest& request) {
    using namespace Protocol::TW2012;
    std::scoped_lock lock(mutex_);

    auto connected = EnsureConnectedLocked();
    if (!connected.ok()) {
        return Result<ItemDbRelocateReply>::Failure(connected.error());
    }

    auto sent = SendFrameLocked(Protocol::Frame{
        kItemDbRelocateRequest.wire,
        EncodeItemDbRelocateRequest(request),
    });
    if (!sent.ok()) {
        const auto error = sent.error();
        ResetLocked();
        return Result<ItemDbRelocateReply>::Failure(error);
    }

    for (;;) {
        auto frame = ReceiveFrameLocked();
        if (!frame.ok()) {
            const auto error = frame.error();
            ResetLocked();
            return Result<ItemDbRelocateReply>::Failure(error);
        }

        if (frame.value().opcode == kS2SHeartbeatRequest.wire) {
            if (!frame.value().payload.empty()) {
                ResetLocked();
                return Result<ItemDbRelocateReply>::Failure(
                    "TW2012 Zone Character heartbeat request had payload");
            }
            auto heartbeat = SendFrameLocked(Protocol::Frame{kS2SHeartbeatAck.wire, {}});
            if (!heartbeat.ok()) {
                const auto error = heartbeat.error();
                ResetLocked();
                return Result<ItemDbRelocateReply>::Failure(error);
            }
            continue;
        }
        if (frame.value().opcode == kS2SHeartbeatAck.wire) continue;

        auto reply = ValidateItemDbRelocateReply(request, frame.value());
        if (!reply.ok()) {
            const auto error = reply.error();
            ResetLocked();
            return Result<ItemDbRelocateReply>::Failure(error);
        }
        return reply;
    }
}

}
