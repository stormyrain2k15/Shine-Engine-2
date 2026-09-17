#include "TW2012/WorldManager/LoginControlClient.h"

#include "Net/TcpClient.h"
#include "Protocol/Ara2016/WorldHandoffPackets.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/S2SPackets.h"

#include <array>
#include <chrono>
#include <thread>
#include <utility>

namespace Shine::TW2012::WorldManager {
namespace {

Result<Protocol::Frame> ReceiveFrame(
    Net::TcpConnection& connection,
    ByteVector& pending,
    std::array<Byte, 8192>& receiveBuffer) {
    for (;;) {
        const auto probe = Protocol::ProbeFrame(pending);
        if (probe.status == Protocol::FrameProbeStatus::Invalid) {
            return Result<Protocol::Frame>::Failure("Login S2S frame rejected: " + probe.error);
        }
        if (probe.status == Protocol::FrameProbeStatus::Ready) {
            ByteVector raw(
                pending.begin(),
                pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
            pending.erase(
                pending.begin(),
                pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
            return Protocol::DecodeFrame(raw);
        }

        auto received = connection.Receive(receiveBuffer);
        if (!received.ok()) return Result<Protocol::Frame>::Failure(received.error());
        if (received.value() == 0) return Result<Protocol::Frame>::Failure("Login S2S disconnected");
        pending.insert(
            pending.end(),
            receiveBuffer.begin(),
            receiveBuffer.begin() + static_cast<std::ptrdiff_t>(received.value()));
    }
}

bool SendFrame(Net::TcpConnection& connection, const Protocol::Frame& frame) {
    auto encoded = Protocol::EncodeFrame(frame);
    if (!encoded.ok()) return false;
    connection.Send(encoded.value());
    return connection.IsOpen();
}

}

LoginControlClient::LoginControlClient(
    const Config& config,
    TransferRegistry& transfers,
    DiagnosticSink diagnostics)
    : config_(config), transfers_(transfers), diagnostics_(std::move(diagnostics)) {
    transfers_.SetBK2006CompactEnabled(
        config_.clientProfile == ClientProfile::BrightKingdom2006);
    transfers_.SetTAW2009CompactEnabled(
        config_.clientProfile == ClientProfile::TAW2009);
}

void LoginControlClient::Run() {
    std::thread([this]() { RunRegistration(); }).detach();
    RunNativeS2S();
}

void LoginControlClient::RunRegistration() {
    for (;;) {
        auto connected = Net::ConnectTcp(config_.loginAddress, config_.loginWorldPort);
        if (!connected.ok()) {
            Log("Login control connect failed: " + connected.error());
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }
        auto connection = std::move(connected).value();
        const std::string registration =
            "REGISTER " + std::to_string(config_.worldId) + ' ' +
            std::to_string(config_.status) + ' ' + config_.playerHost + ' ' +
            std::to_string(config_.playerPort) + "\n";
        connection->Send(ByteView(
            reinterpret_cast<const Byte*>(registration.data()), registration.size()));
        if (!connection->IsOpen()) {
            Log("Login control closed during registration");
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }
        Log("registered world=" + std::to_string(config_.worldId) +
            " status=" + std::to_string(config_.status) +
            " player=" + config_.playerHost + ':' + std::to_string(config_.playerPort));

        std::array<Byte, 1024> buffer{};
        while (connection->IsOpen()) {
            auto received = connection->Receive(buffer);
            if (!received.ok() || received.value() == 0) break;
            Log("unexpected Login control payload after native WILLLOGIN migration");
        }
        Log("Login control disconnected; retrying");
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void LoginControlClient::RunNativeS2S() {
    using namespace Protocol::TW2012;

    for (;;) {
        auto connected = Net::ConnectTcp(config_.loginAddress, config_.loginS2SPort);
        if (!connected.ok()) {
            Log("Login native S2S connect failed: " + connected.error());
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }
        auto connection = std::move(connected).value();
        ByteVector pending;
        std::array<Byte, 8192> receiveBuffer{};

        auto ready = ReceiveFrame(*connection, pending, receiveBuffer);
        if (!ready.ok() || ready.value().opcode != kS2SConnectionReady.wire ||
            !ready.value().payload.empty()) {
            Log("Login native S2S expected 0x0801 RDY");
            connection->Close();
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }

        const S2SConnectionRequest request{
            .echoData = 0,
            .serverToId = 4,
            .serverFromId = 5,
            .serverFromWorldNum = config_.worldId,
            .serverFromZoneNum = 0,
        };
        if (!SendFrame(*connection, Protocol::Frame{
                kS2SConnectionRequest.wire,
                EncodeS2SConnectionRequest(request)})) {
            Log("Login native S2S connection request send failed");
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }

        auto ack = ReceiveFrame(*connection, pending, receiveBuffer);
        if (!ack.ok() || ack.value().opcode != kS2SConnectionAck.wire ||
            ack.value().payload != EncodeS2SConnectionAck(0)) {
            Log("Login native S2S expected 0x0803 ACK");
            connection->Close();
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }
        Log("Login native S2S authenticated world=" + std::to_string(config_.worldId));

        while (connection->IsOpen()) {
            auto frame = ReceiveFrame(*connection, pending, receiveBuffer);
            if (!frame.ok()) break;

            if (frame.value().opcode == kS2SHeartbeatRequest.wire) {
                if (!frame.value().payload.empty() ||
                    !SendFrame(*connection, Protocol::Frame{kS2SHeartbeatAck.wire, {}})) {
                    connection->Close();
                    break;
                }
                continue;
            }
            if (frame.value().opcode == kS2SHeartbeatAck.wire) {
                if (!frame.value().payload.empty()) connection->Close();
                continue;
            }
            if (frame.value().opcode == kWillLoginRequest.wire) {
                if (config_.clientProfile == ClientProfile::Ara2016) {
                    auto willLogin = Protocol::Ara2016::DecodeWillLoginRequest(
                        frame.value().payload);
                    if (!willLogin.ok() || willLogin.value().worldId != config_.worldId) {
                        Log("invalid Ara native WILLLOGIN request");
                        connection->Close();
                        break;
                    }

                    const bool stored = transfers_.Add(willLogin.value());
                    auto ackPayload = Protocol::Ara2016::EncodeWillLoginAck(
                        willLogin.value(),
                        stored);
                    if (!ackPayload.ok() ||
                        !SendFrame(*connection, Protocol::Frame{
                            Protocol::Ara2016::kWillLoginAckWire,
                            ackPayload.ok() ? ackPayload.value() : ByteVector{}})) {
                        connection->Close();
                        break;
                    }
                    Log("Ara native WILLLOGIN userNo=" +
                        std::to_string(willLogin.value().userNo) +
                        " clienthandle=" + std::to_string(willLogin.value().clientHandle) +
                        " spawnapps=" + willLogin.value().spawnApps +
                        " ok=" + std::to_string(stored ? 1 : 0));
                    continue;
                }

                auto willLogin = DecodeWillLoginRequest(frame.value().payload);
                if (!willLogin.ok() || willLogin.value().worldId != config_.worldId) {
                    Log("invalid native WILLLOGIN request");
                    connection->Close();
                    break;
                }

                const bool stored = transfers_.Add(willLogin.value());
                if (!SendFrame(*connection, Protocol::Frame{
                        kWillLoginAck.wire,
                        EncodeWillLoginAck(willLogin.value(), stored)})) {
                    connection->Close();
                    break;
                }
                Log("native WILLLOGIN userNo=" + std::to_string(willLogin.value().userNo) +
                    " clienthandle=" + std::to_string(willLogin.value().clientHandle) +
                    " ok=" + std::to_string(stored ? 1 : 0));
                continue;
            }

            Log("Login native S2S unknown opcode=" + std::to_string(frame.value().opcode) +
                "; preserved without guessed response");
        }

        connection->Close();
        Log("Login native S2S disconnected; retrying");
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void LoginControlClient::Log(const std::string& message) const {
    if (diagnostics_) diagnostics_(message);
}

}
