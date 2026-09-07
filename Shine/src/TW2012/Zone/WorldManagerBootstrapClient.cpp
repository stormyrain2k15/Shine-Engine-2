#include "TW2012/Zone/WorldManagerBootstrapClient.h"

#include "Net/TcpClient.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/MidPackets.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "Protocol/TW2012/ZonePackets.h"
#include "TW2012/Zone/MidBootstrapSession.h"

#include <array>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <utility>

namespace Shine::TW2012::Zone {
namespace {

std::mutex gMidLogMutex;

void LogMid(const std::string& message) {
    std::scoped_lock lock(gMidLogMutex);
    std::cerr << "[tw2012-zone] WMS-MID " << message << '\n' << std::flush;
}

std::string ChannelTag(std::size_t channelIndex) {
    return "channel=" + std::to_string(channelIndex + 1) + '/' +
        std::to_string(kRetailWorldManagerSessionCount) + ' ';
}

std::string Hex(ByteView bytes) {
    if (bytes.empty()) return "<empty>";
    std::ostringstream out;
    out << std::uppercase << std::hex << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i != 0) out << '-';
        out << std::setw(2) << static_cast<unsigned>(bytes[i]);
    }
    return out.str();
}

Result<Protocol::Frame> ReceiveFrame(Net::TcpConnection& connection, ByteVector& pending) {
    std::array<Byte, 4096> buffer{};
    for (;;) {
        const auto probe = Protocol::ProbeFrame(pending);
        if (probe.status == Protocol::FrameProbeStatus::Invalid) {
            return Result<Protocol::Frame>::Failure(
                "retail WM frame rejected: " + probe.error);
        }
        if (probe.status == Protocol::FrameProbeStatus::Ready) {
            ByteVector raw(
                pending.begin(),
                pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
            pending.erase(
                pending.begin(),
                pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
            auto decoded = Protocol::DecodeFrame(raw);
            if (!decoded.ok()) return Result<Protocol::Frame>::Failure(decoded.error());
            return decoded;
        }

        if (!connection.IsOpen()) {
            return Result<Protocol::Frame>::Failure("retail WM socket closed while receiving");
        }
        auto received = connection.Receive(buffer);
        if (!received.ok()) return Result<Protocol::Frame>::Failure(received.error());
        if (received.value() == 0) {
            return Result<Protocol::Frame>::Failure("retail WM peer disconnected");
        }
        pending.insert(
            pending.end(),
            buffer.begin(),
            buffer.begin() + static_cast<std::ptrdiff_t>(received.value()));
    }
}

Result<bool> SendFrame(Net::TcpConnection& connection, const Protocol::Frame& frame) {
    auto encoded = Protocol::EncodeFrame(frame);
    if (!encoded.ok()) return Result<bool>::Failure(encoded.error());
    connection.Send(encoded.value());
    if (!connection.IsOpen()) {
        return Result<bool>::Failure("retail WM socket closed while sending");
    }
    return Result<bool>::Success(true);
}

Result<bool> RunConnected(
    const Config& config,
    const std::vector<Protocol::TW2012::MidMapInfo>& localMidMaps,
    std::size_t channelIndex) {
    using namespace Protocol::TW2012;

    const auto tag = ChannelTag(channelIndex);
    auto connected = Net::ConnectTcp(config.worldManagerHost, config.worldManagerPort);
    if (!connected.ok()) {
        return Result<bool>::Failure("connect failed: " + connected.error());
    }
    auto connection = std::move(connected).value();
    ByteVector pending;
    MidBootstrapSession session(config.worldId, config.zoneId, localMidMaps);

    LogMid(tag + "connected to " + config.worldManagerHost + ':' +
        std::to_string(config.worldManagerPort));

    auto ready = ReceiveFrame(*connection, pending);
    if (!ready.ok()) return Result<bool>::Failure(ready.error());
    LogMid(tag + "RX opcode=0x" + [&] {
        std::ostringstream out;
        out << std::uppercase << std::hex << std::setw(4) << std::setfill('0')
            << static_cast<unsigned>(ready.value().opcode);
        return out.str();
    }() + " payload=" + Hex(ready.value().payload));

    auto request = session.OnReady(ready.value());
    if (!request.ok()) return Result<bool>::Failure(request.error());
    auto sent = SendFrame(*connection, request.value());
    if (!sent.ok()) return sent;
    LogMid(tag + "TX 0x0802 Zone(6)->WM(5) world=" + std::to_string(config.worldId) +
        " zone=" + std::to_string(config.zoneId) + " key=11");

    for (;;) {
        auto frame = ReceiveFrame(*connection, pending);
        if (!frame.ok()) return Result<bool>::Failure(frame.error());

        std::ostringstream opcode;
        opcode << std::uppercase << std::hex << std::setw(4) << std::setfill('0')
               << static_cast<unsigned>(frame.value().opcode);
        LogMid(tag + "RX opcode=0x" + opcode.str() +
            " payload=" + Hex(frame.value().payload));

        if (frame.value().opcode == kMidGetMapInfoRequest.wire) {
            auto decoded = DecodeMidGetMapInfoRequest(frame.value().payload);
            if (decoded.ok()) {
                std::ostringstream names;
                for (std::size_t i = 0; i < decoded.value().mapNames.size(); ++i) {
                    if (i != 0) names << ',';
                    names << MidName3Text(decoded.value().mapNames[i]);
                }
                LogMid(tag + "NC_MID_GET_MAP_INFO_REQ maps=" +
                    std::to_string(decoded.value().mapNames.size()) +
                    " names=[" + names.str() + ']');
            }
        }

        const auto wasAuthenticated = session.authenticated();
        auto response = session.OnFrame(frame.value());
        if (!response.ok()) return Result<bool>::Failure(response.error());
        if (!wasAuthenticated && session.authenticated()) {
            LogMid(tag + "authenticated; retail Zone WMS channel active");
        }

        if (!response.value().has_value()) continue;
        sent = SendFrame(*connection, *response.value());
        if (!sent.ok()) return sent;

        if (response.value()->opcode == 0x180F) {
            LogMid(tag + "TX 0x180F NC_MAP_REGIST_CMD maps=" +
                std::to_string(kRetailMapRegistrationRecordCount) +
                " payload=" + std::to_string(response.value()->payload.size()));
        } else if (response.value()->opcode == kMidGetMapInfoAck.wire) {
            auto decoded = DecodeMidGetMapInfoAck(response.value()->payload);
            const auto count = decoded.ok() ? decoded.value().size() : 0;
            LogMid(tag + "TX 0xC002 NC_MID_GET_MAP_INFO_ACK maps=" + std::to_string(count) +
                " payload=" + Hex(response.value()->payload));
        } else if (response.value()->opcode == kS2SHeartbeatAck.wire) {
            LogMid(tag + "TX 0x0805 HEARTBEAT_ACK");
        }
    }
}

}

WorldManagerBootstrapClient::WorldManagerBootstrapClient(
    const Config& config,
    std::vector<Protocol::TW2012::MidMapInfo> localMidMaps)
    : config_(config),
      localMidMaps_(std::move(localMidMaps)) {}

void WorldManagerBootstrapClient::Start() {
    if (started_.exchange(true)) return;

    const auto config = config_;
    const auto localMidMaps = localMidMaps_;
    LogMid("startup fanout armed for " + config.worldManagerHost + ':' +
        std::to_string(config.worldManagerPort) +
        " sessions=" + std::to_string(kRetailWorldManagerSessionCount) +
        " MID maps=" + std::to_string(localMidMaps.size()));

    for (std::size_t channelIndex = 0;
         channelIndex < kRetailWorldManagerSessionCount;
         ++channelIndex) {
        std::thread([config, localMidMaps, channelIndex] {
            std::size_t retryCount = 0;
            for (;;) {
                auto result = RunConnected(config, localMidMaps, channelIndex);
                ++retryCount;
                if (!result.ok()) {
                    if (retryCount == 1 || retryCount % 10 == 0) {
                        LogMid(ChannelTag(channelIndex) + "session ended: " + result.error() +
                            "; reconnecting (attempt " + std::to_string(retryCount) + ')');
                    }
                } else {
                    retryCount = 0;
                }
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        }).detach();
    }
}

}
