#include "TW2012/GameLogService/Server.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/S2SCaptureTrace.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/GameLogService/S2SSession.h"

#include <array>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <thread>

namespace Shine::TW2012::GameLogService {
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
}

Server::Server(Config config)
    : config_(std::move(config)),
      server_(config_.bindAddress, config_.port) {}

void Server::Run() {
    Log("accepting S2S connections on " + config_.bindAddress + ':' + std::to_string(config_.port));

    for (;;) {
        auto accepted = server_.Accept();
        if (!accepted.ok()) {
            Log("S2S accept failed: " + accepted.error());
            continue;
        }

        const auto connectionId = nextConnectionId_.fetch_add(1);
        Log("GAMELOG-S2S conn=" + std::to_string(connectionId) + " accepted");
        std::thread([this, connectionId, connection = std::move(accepted).value()]() mutable {
            ServeConnection(connectionId, std::move(connection));
        }).detach();
    }
}

void Server::ServeConnection(
    std::uint64_t connectionId,
    std::unique_ptr<Net::TcpConnection> connection) {
    using namespace Protocol::TW2012;

    const auto log = [this, connectionId](const std::string& message) {
        Log("GAMELOG-S2S conn=" + std::to_string(connectionId) + ' ' + message);
    };

    S2SSession session(config_.serverId);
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
    log("S2S RDY sent");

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
            "GAMELOG-S2S",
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
                return;
            }

            Log(FormatS2SFrameTrace("GAMELOG-S2S", connectionId, frame.value(), rawFrame));

            const bool wasAuthenticated = session.authenticated();
            auto response = session.OnFrame(frame.value());
            if (!response.ok()) {
                log("S2S protocol rejected: " + response.error());
                connection->Close();
                return;
            }

            if (!wasAuthenticated && session.authenticated()) {
                const auto& identity = session.remoteIdentity();
                if (identity.has_value()) {
                    log("S2S REQ from server=" + std::to_string(identity->serverId) +
                        " world=" + std::to_string(identity->worldId) +
                        " zone=" + std::to_string(identity->zoneId));
                }
            }

            if (session.authenticated() &&
                frame.value().opcode != kS2SConnectionRequest.wire &&
                frame.value().opcode != kS2SHeartbeatRequest.wire &&
                frame.value().opcode != kS2SHeartbeatAck.wire) {
                const auto& identity = session.remoteIdentity();
                log("CAPTURE from_server=" +
                    std::to_string(identity.has_value() ? identity->serverId : 0) +
                    " opcode=0x" + Opcode(frame.value().opcode) +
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
                return;
            }
            connection->Send(encoded.value());
            if (!connection->IsOpen()) return;

            if (response.value()->opcode == kS2SConnectionAck.wire) {
                log("S2S ACK sent; session authenticated");
            } else if (response.value()->opcode == kS2SHeartbeatAck.wire) {
                log("S2S HEARTBEAT_ACK sent");
            }
        }
    }

    log("S2S peer disconnected");
}

void Server::Log(const std::string& message) {
    std::lock_guard<std::mutex> lock(logMutex_);
    std::cerr << "[tw2012-gamelog] " << message << '\n' << std::flush;
}

}
