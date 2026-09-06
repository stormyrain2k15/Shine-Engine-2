#include "TW2012/Login/WorldManagerS2SHub.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/S2SCaptureTrace.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "Protocol/TW2012/S2SUserCount.h"
#include "TW2012/Login/WorldManagerS2SSession.h"

#include <array>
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
      populationSink_(std::move(populationSink)) {}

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
        std::thread([this, connectionId, connection = std::move(accepted).value()]() mutable {
            ServeConnection(connectionId, std::move(connection));
        }).detach();
    }
}

void WorldManagerS2SHub::ServeConnection(
    std::uint64_t connectionId,
    std::unique_ptr<Net::TcpConnection> connection) {
    using namespace Protocol::TW2012;

    const auto log = [this, connectionId](const std::string& message) {
        Log("LOGIN-WM-S2S conn=" + std::to_string(connectionId) + ' ' + message);
    };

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

            Log(FormatS2SFrameTrace("LOGIN-WM-S2S", connectionId, frame.value(), rawFrame));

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

            if (session.authenticated() && frame.value().opcode == kS2SUserCountCommand.wire) {
                auto userCount = DecodeS2SUserCountCommand(frame.value().payload);
                const auto& identity = session.remoteIdentity();
                if (!userCount.ok() || !identity.has_value()) {
                    log("NC_MISC_USER_COUNT_CMD state unavailable after validation");
                    connection->Close();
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
                return;
            }
            connection->Send(encoded.value());
            if (!connection->IsOpen()) return;

            if (response.value()->opcode == kS2SConnectionAck.wire) {
                log("S2S ACK sent raw=" + Hex(encoded.value()) + "; session authenticated");
            } else if (response.value()->opcode == kS2SHeartbeatAck.wire) {
                log("S2S HEARTBEAT_ACK sent raw=" + Hex(encoded.value()));
            }
        }
    }

    if (session.authenticated() && populationSink_ && session.remoteIdentity().has_value()) {
        populationSink_(session.remoteIdentity()->worldId, 0, 0);
    }
    log("S2S peer disconnected");
}

void WorldManagerS2SHub::Log(const std::string& message) const {
    if (diagnostics_) diagnostics_(message);
}

}
