#include "TW2012/Login/WorldManagerS2SHub.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/S2SCaptureTrace.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "Protocol/TW2012/S2SUserCount.h"
#include "TW2012/Login/AraTransferWire.h"
#include "TW2012/Login/WorldManagerS2SSession.h"

#include <array>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <thread>
#include <utility>

namespace Shine::TW2012::Login {
namespace {
std::string Hex(ByteView bytes) {
    std::ostringstream out;
    out << std::hex << std::uppercase << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i != 0) out << '-';
        out << std::setw(2) << static_cast<unsigned>(bytes[i]);
    }
    return out.str();
}

std::string Opcode(std::uint16_t opcode) {
    std::ostringstream out;
    out << std::hex << std::uppercase << std::setw(4) << std::setfill('0')
        << static_cast<unsigned>(opcode);
    return out.str();
}

std::uint32_t AckKey(const Protocol::TW2012::WillLoginRequest& request) {
    const auto slot = Protocol::TW2012::FoldTransferValidation(request.validation);
    return (static_cast<std::uint32_t>(request.clientHandle) << 11U) |
           static_cast<std::uint32_t>(slot & 0x07FFU);
}

std::uint32_t AraAckKey(const Protocol::Ara2016::WillLoginRequest& request) {
    const auto slot = Protocol::TW2012::FoldTransferValidation(request.validation);
    return (static_cast<std::uint32_t>(request.clientHandle) << 11U) |
           static_cast<std::uint32_t>(slot & 0x07FFU);
}

std::optional<std::uint16_t> ClientHandlePrefix(ByteView payload) {
    if (payload.size() < 2) return std::nullopt;
    return static_cast<std::uint16_t>(payload[0]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(payload[1]) << 8U);
}

bool SameRequest(
    const Protocol::TW2012::WillLoginRequest& left,
    const Protocol::TW2012::WillLoginRequest& right) {
    return left.clientHandle == right.clientHandle &&
           left.worldId == right.worldId &&
           left.userNo == right.userNo &&
           left.userId == right.userId &&
           left.validation == right.validation;
}
}

WorldManagerS2SHub::WorldManagerS2SHub(
    std::string bindAddress,
    std::uint16_t port,
    DiagnosticSink diagnostics,
    PopulationSink populationSink)
    : bindAddress_(std::move(bindAddress)),
      port_(port),
      server_(bindAddress_, port_),
      diagnostics_(std::move(diagnostics)),
      populationSink_(std::move(populationSink)),
      randState_(static_cast<std::uint32_t>(
          std::chrono::high_resolution_clock::now().time_since_epoch().count())) {}

void WorldManagerS2SHub::Run() {
    Log("native WM S2S accepting on " + bindAddress_ + ':' + std::to_string(port_));

    for (;;) {
        auto accepted = server_.Accept();
        if (!accepted.ok()) {
            Log("native WM S2S accept failed: " + accepted.error());
            continue;
        }

        const auto connectionId = nextConnectionId_.fetch_add(1);
        Log("LOGIN-WM-S2S conn=" + std::to_string(connectionId) + " accepted");
        std::shared_ptr<Net::TcpConnection> connection(std::move(accepted).value());
        std::thread([this, connectionId, connection]() {
            ServeConnection(connectionId, connection);
        }).detach();
    }
}

std::uint16_t WorldManagerS2SHub::AllocateTransferSlot(std::uint8_t worldId) {
    std::lock_guard lock(channelsMutex_);
    auto& counter = transferCounters_[worldId];
    counter = static_cast<std::uint16_t>(
        (static_cast<std::uint32_t>(counter) + 1U) %
        Protocol::TW2012::kWorldTransferSlotCount);
    return counter;
}

std::array<Byte, Protocol::TW2012::kWillLoginValidationWidth>
WorldManagerS2SHub::MakeValidation(std::uint16_t slot) {
    std::lock_guard lock(randMutex_);
    return Protocol::TW2012::GenerateTransferValidation(slot, randState_);
}

std::optional<ByteVector> WorldManagerS2SHub::PrepareTransfer(
    std::uint8_t worldId,
    std::uint16_t clientHandle,
    std::uint32_t userNo,
    std::string_view userId) {
    using namespace Protocol::TW2012;

    std::shared_ptr<Channel> channel;
    {
        std::lock_guard lock(channelsMutex_);
        const auto it = channels_.find(worldId);
        if (it == channels_.end()) return std::nullopt;
        channel = it->second;
    }
    if (!channel->active.load() || !channel->connection->IsOpen()) return std::nullopt;

    const auto slot = AllocateTransferSlot(worldId);
    const auto validation = MakeValidation(slot);
    const WillLoginRequest request{
        .clientHandle = clientHandle,
        .worldId = worldId,
        .userNo = userNo,
        .userId = PackLoginUserId(userId),
        .validation = validation,
    };
    const auto key = AckKey(request);

    auto encoded = Protocol::EncodeFrame(Protocol::Frame{
        kWillLoginRequest.wire,
        EncodeWillLoginRequest(request),
    });
    if (!encoded.ok()) return std::nullopt;

    {
        std::lock_guard ackLock(channel->ackMutex);
        channel->acks.erase(key);
    }
    {
        std::lock_guard sendLock(channel->sendMutex);
        if (!channel->active.load() || !channel->connection->IsOpen()) return std::nullopt;
        channel->connection->Send(encoded.value());
    }
    if (!channel->connection->IsOpen()) return std::nullopt;

    std::unique_lock ackLock(channel->ackMutex);
    const bool ready = channel->ackCv.wait_for(
        ackLock,
        std::chrono::seconds(2),
        [&]() {
            return channel->acks.contains(key) ||
                   !channel->active.load() ||
                   !channel->connection->IsOpen();
        });
    if (!ready || !channel->active.load() || !channel->connection->IsOpen()) {
        channel->acks.erase(key);
        return std::nullopt;
    }

    const auto it = channel->acks.find(key);
    if (it == channel->acks.end()) return std::nullopt;
    const auto ack = it->second;
    channel->acks.erase(it);
    ackLock.unlock();

    if (!ack.ok || !SameRequest(ack.request, request)) return std::nullopt;

    return ByteVector(validation.begin(), validation.end());
}

std::optional<ByteVector> WorldManagerS2SHub::PrepareAraTransfer(
    std::uint8_t worldId,
    std::uint16_t clientHandle,
    std::uint32_t userNo,
    std::string_view userId,
    std::string_view spawnApps) {
    std::shared_ptr<Channel> channel;
    {
        std::lock_guard lock(channelsMutex_);
        const auto it = channels_.find(worldId);
        if (it == channels_.end()) return std::nullopt;
        channel = it->second;
    }
    if (!channel->active.load() || !channel->connection->IsOpen()) return std::nullopt;

    const auto slot = AllocateTransferSlot(worldId);
    const auto validation = MakeValidation(slot);
    auto routed = BuildAraWillLoginFrame(
        worldId,
        clientHandle,
        userNo,
        userId,
        spawnApps,
        validation);
    if (!routed.ok()) return std::nullopt;

    const auto request = routed.value().request;
    const auto key = AraAckKey(request);
    auto encoded = Protocol::EncodeFrame(routed.value().frame);
    if (!encoded.ok()) return std::nullopt;

    {
        std::lock_guard ackLock(channel->ackMutex);
        channel->araAcks.erase(key);
        channel->araPending[clientHandle] = request;
    }
    {
        std::lock_guard sendLock(channel->sendMutex);
        if (!channel->active.load() || !channel->connection->IsOpen()) {
            std::lock_guard ackLock(channel->ackMutex);
            channel->araPending.erase(clientHandle);
            return std::nullopt;
        }
        channel->connection->Send(encoded.value());
    }
    if (!channel->connection->IsOpen()) {
        std::lock_guard ackLock(channel->ackMutex);
        channel->araPending.erase(clientHandle);
        return std::nullopt;
    }

    std::unique_lock ackLock(channel->ackMutex);
    const bool ready = channel->ackCv.wait_for(
        ackLock,
        std::chrono::seconds(2),
        [&]() {
            return channel->araAcks.contains(key) ||
                   !channel->active.load() ||
                   !channel->connection->IsOpen();
        });
    if (!ready || !channel->active.load() || !channel->connection->IsOpen()) {
        channel->araAcks.erase(key);
        channel->araPending.erase(clientHandle);
        return std::nullopt;
    }

    const auto it = channel->araAcks.find(key);
    if (it == channel->araAcks.end()) {
        channel->araPending.erase(clientHandle);
        return std::nullopt;
    }
    const auto ackPayload = it->second;
    channel->araAcks.erase(it);
    channel->araPending.erase(clientHandle);
    ackLock.unlock();

    auto validationResult = ValidateAraWillLoginAck(request, ackPayload);
    if (!validationResult.ok()) return std::nullopt;
    return std::move(validationResult).value();
}

void WorldManagerS2SHub::RegisterChannel(const std::shared_ptr<Channel>& channel) {
    std::shared_ptr<Channel> old;
    {
        std::lock_guard lock(channelsMutex_);
        const auto it = channels_.find(channel->worldId);
        if (it != channels_.end()) old = it->second;
        channels_[channel->worldId] = channel;
        channel->active.store(true);
    }
    if (old && old != channel) {
        old->active.store(false);
        old->ackCv.notify_all();
    }
}

void WorldManagerS2SHub::UnregisterChannel(const std::shared_ptr<Channel>& channel) {
    channel->active.store(false);
    channel->ackCv.notify_all();
    std::lock_guard lock(channelsMutex_);
    const auto it = channels_.find(channel->worldId);
    if (it != channels_.end() && it->second == channel) {
        channels_.erase(it);
    }
}

void WorldManagerS2SHub::ServeConnection(
    std::uint64_t connectionId,
    std::shared_ptr<Net::TcpConnection> connection) {
    using namespace Protocol::TW2012;

    const auto log = [this, connectionId](const std::string& message) {
        Log("LOGIN-WM-S2S conn=" + std::to_string(connectionId) + ' ' + message);
    };

    auto channel = std::make_shared<Channel>();
    channel->connection = connection;

    WorldManagerS2SSession session;
    auto ready = session.OnAccepted();
    if (!ready.ok()) {
        log("S2S ready state failed: " + ready.error());
        connection->Close();
        return;
    }

    auto encodedReady = Protocol::EncodeFrame(ready.value());
    if (!encodedReady.ok()) {
        log("S2S RDY encode failed: " + encodedReady.error());
        connection->Close();
        return;
    }
    connection->Send(encodedReady.value());
    if (!connection->IsOpen()) return;
    log("S2S RDY sent raw=" + Hex(encodedReady.value()));

    ByteVector pending;
    std::array<Byte, 8192> receiveBuffer{};

    while (connection->IsOpen()) {
        auto received = connection->Receive(receiveBuffer);
        if (!received.ok()) {
            log("S2S receive failed: " + received.error());
            break;
        }
        if (received.value() == 0) break;

        Log(FormatS2SRawChunkTrace(
            "LOGIN-WM-S2S",
            connectionId,
            ByteView(receiveBuffer.data(), received.value())));

        pending.insert(
            pending.end(),
            receiveBuffer.begin(),
            receiveBuffer.begin() + static_cast<std::ptrdiff_t>(received.value()));

        for (;;) {
            const auto probe = Protocol::ProbeFrame(pending);
            if (probe.status == Protocol::FrameProbeStatus::NeedMore) break;
            if (probe.status == Protocol::FrameProbeStatus::Invalid) {
                log("S2S frame rejected: " + probe.error);
                connection->Close();
                UnregisterChannel(channel);
                return;
            }

            ByteVector rawFrame(
                pending.begin(),
                pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
            pending.erase(
                pending.begin(),
                pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));

            auto frame = Protocol::DecodeFrame(rawFrame);
            if (!frame.ok()) {
                log("S2S frame decode failed: " + frame.error());
                connection->Close();
                UnregisterChannel(channel);
                return;
            }

            Log(FormatS2SFrameTrace("LOGIN-WM-S2S", connectionId, frame.value(), rawFrame));

            if (session.authenticated() && frame.value().opcode == kWillLoginAck.wire) {
                std::optional<Protocol::Ara2016::WillLoginRequest> pendingAra;
                const auto clientHandle = ClientHandlePrefix(frame.value().payload);
                if (clientHandle.has_value()) {
                    std::lock_guard ackLock(channel->ackMutex);
                    const auto pendingIt = channel->araPending.find(*clientHandle);
                    if (pendingIt != channel->araPending.end()) {
                        pendingAra = pendingIt->second;
                    }
                }

                if (pendingAra.has_value()) {
                    auto ack = Protocol::Ara2016::DecodeWillLoginAck(frame.value().payload);
                    if (!ack.ok()) {
                        log("Ara WILLLOGIN_ACK decode failed: " + ack.error());
                        connection->Close();
                        UnregisterChannel(channel);
                        return;
                    }
                    if (!SameAraWillLoginRequest(ack.value().request, *pendingAra) ||
                        ack.value().request.worldId != channel->worldId) {
                        log("Ara WILLLOGIN_ACK request mismatch");
                        connection->Close();
                        UnregisterChannel(channel);
                        return;
                    }
                    const auto ackSlot = FoldTransferValidation(ack.value().request.validation);
                    if (ackSlot >= kWorldTransferSlotCount) {
                        log("Ara WILLLOGIN_ACK validation slot out of range");
                        connection->Close();
                        UnregisterChannel(channel);
                        return;
                    }
                    const auto key = AraAckKey(*pendingAra);
                    {
                        std::lock_guard ackLock(channel->ackMutex);
                        const auto stillPending = channel->araPending.find(*clientHandle);
                        if (stillPending != channel->araPending.end() &&
                            SameAraWillLoginRequest(stillPending->second, *pendingAra)) {
                            channel->araAcks[key] = frame.value().payload;
                            channel->araPending.erase(stillPending);
                        }
                    }
                    channel->ackCv.notify_all();
                    log("Ara WILLLOGIN_ACK clienthandle=" +
                        std::to_string(ack.value().request.clientHandle) +
                        " ok=" + std::to_string(ack.value().ok ? 1 : 0));
                    continue;
                }

                auto ack = DecodeWillLoginAck(frame.value().payload);
                if (!ack.ok()) {
                    log("WILLLOGIN_ACK decode failed: " + ack.error());
                    connection->Close();
                    UnregisterChannel(channel);
                    return;
                }
                if (ack.value().request.worldId != channel->worldId) {
                    log("WILLLOGIN_ACK world mismatch");
                    connection->Close();
                    UnregisterChannel(channel);
                    return;
                }
                const auto ackSlot = FoldTransferValidation(ack.value().request.validation);
                if (ackSlot >= kWorldTransferSlotCount) {
                    log("WILLLOGIN_ACK validation slot out of range");
                    connection->Close();
                    UnregisterChannel(channel);
                    return;
                }
                const auto key = AckKey(ack.value().request);
                {
                    std::lock_guard ackLock(channel->ackMutex);
                    channel->acks[key] = ack.value();
                }
                channel->ackCv.notify_all();
                log("WILLLOGIN_ACK clienthandle=" +
                    std::to_string(ack.value().request.clientHandle) +
                    " ok=" + std::to_string(ack.value().ok ? 1 : 0));
                continue;
            }

            const bool wasAuthenticated = session.authenticated();
            auto response = session.OnFrame(frame.value());
            if (!response.ok()) {
                log("S2S protocol rejected: " + response.error());
                connection->Close();
                UnregisterChannel(channel);
                return;
            }

            if (!wasAuthenticated && session.authenticated()) {
                const auto& identity = session.remoteIdentity();
                if (identity.has_value()) {
                    channel->worldId = identity->worldId;
                    log("S2S REQ from server=" + std::to_string(identity->serverId) +
                        " world=" + std::to_string(identity->worldId) +
                        " zone=" + std::to_string(identity->zoneId));
                }
            }

            if (session.authenticated() && frame.value().opcode == kS2SUserCountCommand.wire) {
                auto userCount = DecodeS2SUserCountCommand(frame.value().payload);
                const auto& identity = session.remoteIdentity();
                if (!userCount.ok() || !identity.has_value()) {
                    log("NC_MISC_USER_COUNT_CMD state unavailable after validation");
                    connection->Close();
                    UnregisterChannel(channel);
                    return;
                }
                if (populationSink_) {
                    populationSink_(
                        identity->worldId,
                        userCount.value().currentUsers,
                        userCount.value().maxUsers);
                }
                log("NC_MISC_USER_COUNT_CMD world=" + std::to_string(identity->worldId) +
                    " current=" + std::to_string(userCount.value().currentUsers) +
                    " max=" + std::to_string(userCount.value().maxUsers));
            }

            if (session.authenticated() &&
                frame.value().opcode != kS2SConnectionRequest.wire &&
                frame.value().opcode != kS2SHeartbeatRequest.wire &&
                frame.value().opcode != kS2SHeartbeatAck.wire &&
                frame.value().opcode != kS2SUserCountCommand.wire) {
                log("CAPTURE opcode=0x" + Opcode(frame.value().opcode) +
                    " payload=" + std::to_string(frame.value().payload.size()) +
                    " raw=" + Hex(rawFrame));
                log("CAPTURE plaintext=" +
                    (frame.value().payload.empty() ? std::string("<empty>") : Hex(frame.value().payload)) +
                    "; no response guessed");
            }

            if (!response.value().has_value()) {
                if (frame.value().opcode == kS2SHeartbeatAck.wire) {
                    log("S2S HEARTBEAT_ACK received");
                }
                continue;
            }

            auto encoded = Protocol::EncodeFrame(*response.value());
            if (!encoded.ok()) {
                log("S2S response encode failed: " + encoded.error());
                connection->Close();
                UnregisterChannel(channel);
                return;
            }
            {
                std::lock_guard sendLock(channel->sendMutex);
                connection->Send(encoded.value());
            }
            if (!connection->IsOpen()) {
                UnregisterChannel(channel);
                return;
            }

            if (response.value()->opcode == kS2SConnectionAck.wire) {
                RegisterChannel(channel);
                log("S2S ACK sent raw=" + Hex(encoded.value()) + "; session authenticated");
            } else if (response.value()->opcode == kS2SHeartbeatAck.wire) {
                log("S2S HEARTBEAT_ACK sent raw=" + Hex(encoded.value()));
            }
        }
    }

    if (session.authenticated() && populationSink_ && session.remoteIdentity().has_value()) {
        populationSink_(session.remoteIdentity()->worldId, 0, 0);
    }
    UnregisterChannel(channel);
    log("S2S peer disconnected");
}

void WorldManagerS2SHub::Log(const std::string& message) const {
    if (diagnostics_) diagnostics_(message);
}

}
