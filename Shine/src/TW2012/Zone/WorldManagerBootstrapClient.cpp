#include "TW2012/Zone/WorldManagerBootstrapClient.h"

#include "Net/TcpClient.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/ItemDbPackets.h"
#include "Protocol/TW2012/MidPackets.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "Protocol/TW2012/ZonePackets.h"
#include "Protocol/TW2012/ZoneS2SPackets.h"
#include "TW2012/Zone/MidBootstrapSession.h"

#include <array>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <optional>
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

std::string OpcodeText(std::uint16_t opcode) {
    std::ostringstream out;
    out << std::uppercase << std::hex << std::setw(4) << std::setfill('0')
        << static_cast<unsigned>(opcode);
    return out.str();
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

std::optional<std::uint16_t> RoutedPlayerHandle(const Protocol::Frame& frame) {
    if (frame.opcode < 0x1000 || frame.opcode > 0x10FF || frame.payload.size() < 2) {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(frame.payload[0]) |
        (static_cast<std::uint16_t>(frame.payload[1]) << 8));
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

Result<bool> SendFrameDirect(Net::TcpConnection& connection, const Protocol::Frame& frame) {
    auto encoded = Protocol::EncodeFrame(frame);
    if (!encoded.ok()) return Result<bool>::Failure(encoded.error());
    connection.Send(encoded.value());
    if (!connection.IsOpen()) {
        return Result<bool>::Failure("retail WM socket closed while sending");
    }
    return Result<bool>::Success(true);
}

}

WorldManagerBootstrapClient::WorldManagerBootstrapClient(
    const Config& config,
    std::vector<Protocol::TW2012::MidMapInfo> localMidMaps)
    : config_(config),
      localMidMaps_(std::move(localMidMaps)) {
    channels_.reserve(kRetailWorldManagerSessionCount);
    for (std::size_t i = 0; i < kRetailWorldManagerSessionCount; ++i) {
        channels_.push_back(std::make_shared<ChannelState>());
    }
}

void WorldManagerBootstrapClient::PublishChannel(
    std::size_t channelIndex,
    std::shared_ptr<Net::TcpConnection> connection) {
    auto& state = *channels_.at(channelIndex);
    {
        std::scoped_lock lock(state.mutex);
        state.connection = std::move(connection);
        state.authenticated = true;
    }
    channelReadyCv_.notify_all();
}

void WorldManagerBootstrapClient::ClearChannel(std::size_t channelIndex) {
    auto& state = *channels_.at(channelIndex);
    {
        std::scoped_lock lock(state.mutex);
        state.authenticated = false;
        state.connection.reset();
    }
    channelReadyCv_.notify_all();
}

Result<bool> WorldManagerBootstrapClient::SendOnChannel(
    std::size_t channelIndex,
    const Protocol::Frame& frame) {
    auto encoded = Protocol::EncodeFrame(frame);
    if (!encoded.ok()) return Result<bool>::Failure(encoded.error());

    auto& state = *channels_.at(channelIndex);
    std::scoped_lock lock(state.mutex);
    if (!state.authenticated || !state.connection || !state.connection->IsOpen()) {
        return Result<bool>::Failure("retail WM channel is not authenticated");
    }
    state.connection->Send(encoded.value());
    if (!state.connection->IsOpen()) {
        state.authenticated = false;
        return Result<bool>::Failure("retail WM channel closed while sending");
    }
    return Result<bool>::Success(true);
}

Result<std::size_t> WorldManagerBootstrapClient::SendGameplayFrame(
    const Protocol::Frame& frame) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(8);
    while (std::chrono::steady_clock::now() < deadline) {
        const auto start = static_cast<std::size_t>(
            nextGameplayChannel_.fetch_add(1) % kRetailWorldManagerSessionCount);
        for (std::size_t attempt = 0; attempt < kRetailWorldManagerSessionCount; ++attempt) {
            const auto index = (start + attempt) % kRetailWorldManagerSessionCount;
            auto sent = SendOnChannel(index, frame);
            if (sent.ok()) return Result<std::size_t>::Success(index);
        }

        std::unique_lock waitLock(channelReadyMutex_);
        channelReadyCv_.wait_for(waitLock, std::chrono::milliseconds(100));
    }
    return Result<std::size_t>::Failure(
        "no authenticated retail WM channel available for gameplay packet");
}

bool WorldManagerBootstrapClient::RouteTransferFrame(const Protocol::Frame& frame) {
    const auto playerHandle = RoutedPlayerHandle(frame);
    if (!playerHandle.has_value()) return false;

    {
        std::scoped_lock lock(transferMutex_);
        if (pendingTransfers_.find(*playerHandle) == pendingTransfers_.end()) return false;
        transferFrames_[*playerHandle].push_back(frame);
    }
    transferCv_.notify_all();
    return true;
}

Result<Protocol::Frame> WorldManagerBootstrapClient::WaitTransferFrame(
    std::uint16_t playerHandle) {
    std::unique_lock lock(transferMutex_);
    const auto ready = transferCv_.wait_for(
        lock,
        std::chrono::seconds(10),
        [&] {
            const auto it = transferFrames_.find(playerHandle);
            return it != transferFrames_.end() && !it->second.empty();
        });
    if (!ready) {
        return Result<Protocol::Frame>::Failure(
            "timed out waiting for retail WM character-transfer frame");
    }

    auto& queue = transferFrames_[playerHandle];
    auto frame = std::move(queue.front());
    queue.pop_front();
    return Result<Protocol::Frame>::Success(std::move(frame));
}

void WorldManagerBootstrapClient::ClearTransfer(std::uint16_t playerHandle) {
    std::scoped_lock lock(transferMutex_);
    pendingTransfers_.erase(playerHandle);
    transferFrames_.erase(playerHandle);
}

Result<bool> WorldManagerBootstrapClient::RunConnected(std::size_t channelIndex) {
    using namespace Protocol::TW2012;

    const auto tag = ChannelTag(channelIndex);
    auto connected = Net::ConnectTcp(config_.worldManagerHost, config_.worldManagerPort);
    if (!connected.ok()) {
        return Result<bool>::Failure("connect failed: " + connected.error());
    }
    std::shared_ptr<Net::TcpConnection> connection(std::move(connected).value());
    ByteVector pending;
    MidBootstrapSession session(config_.worldId, config_.zoneId, localMidMaps_);

    LogMid(tag + "connected to " + config_.worldManagerHost + ':' +
        std::to_string(config_.worldManagerPort));

    auto ready = ReceiveFrame(*connection, pending);
    if (!ready.ok()) return Result<bool>::Failure(ready.error());
    LogMid(tag + "RX opcode=0x" + OpcodeText(ready.value().opcode) +
        " payload=" + Hex(ready.value().payload));

    auto request = session.OnReady(ready.value());
    if (!request.ok()) return Result<bool>::Failure(request.error());
    auto sent = SendFrameDirect(*connection, request.value());
    if (!sent.ok()) return sent;
    LogMid(tag + "TX 0x0802 Zone(6)->WM(5) world=" + std::to_string(config_.worldId) +
        " zone=" + std::to_string(config_.zoneId) + " key=11");

    for (;;) {
        auto frame = ReceiveFrame(*connection, pending);
        if (!frame.ok()) return Result<bool>::Failure(frame.error());

        LogMid(tag + "RX opcode=0x" + OpcodeText(frame.value().opcode) +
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
            if (!response.value().has_value()) {
                return Result<bool>::Failure(
                    "retail WM authenticated without Zone map registration response");
            }
            sent = SendFrameDirect(*connection, *response.value());
            if (!sent.ok()) return sent;
            if (response.value()->opcode == 0x180F) {
                LogMid(tag + "TX 0x180F NC_MAP_REGIST_CMD maps=" +
                    std::to_string(kRetailMapRegistrationRecordCount) +
                    " payload=" + std::to_string(response.value()->payload.size()));
            }
            PublishChannel(channelIndex, connection);
            LogMid(tag + "authenticated; retail Zone WMS gameplay channel active");
            continue;
        }

        if (response.value().has_value()) {
            sent = SendOnChannel(channelIndex, *response.value());
            if (!sent.ok()) return sent;

            if (response.value()->opcode == kMidGetMapInfoAck.wire) {
                auto decoded = DecodeMidGetMapInfoAck(response.value()->payload);
                const auto count = decoded.ok() ? decoded.value().size() : 0;
                LogMid(tag + "TX 0xC002 NC_MID_GET_MAP_INFO_ACK maps=" +
                    std::to_string(count) + " payload=" + Hex(response.value()->payload));
            } else if (response.value()->opcode == kS2SHeartbeatAck.wire) {
                LogMid(tag + "TX 0x0805 HEARTBEAT_ACK");
            }
            continue;
        }

        if (session.authenticated() && RouteTransferFrame(frame.value())) {
            const auto handle = RoutedPlayerHandle(frame.value());
            LogMid(tag + "dispatch player=" + std::to_string(*handle) +
                " opcode=0x" + OpcodeText(frame.value().opcode));
        }
    }
}

void WorldManagerBootstrapClient::Start() {
    if (started_.exchange(true)) return;

    LogMid("startup fanout armed for " + config_.worldManagerHost + ':' +
        std::to_string(config_.worldManagerPort) +
        " sessions=" + std::to_string(kRetailWorldManagerSessionCount) +
        " MID maps=" + std::to_string(localMidMaps_.size()));

    for (std::size_t channelIndex = 0;
         channelIndex < kRetailWorldManagerSessionCount;
         ++channelIndex) {
        std::thread([this, channelIndex] {
            std::size_t retryCount = 0;
            for (;;) {
                auto result = RunConnected(channelIndex);
                ClearChannel(channelIndex);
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

Result<CharacterTransferResult> WorldManagerBootstrapClient::BeginCharacterTransfer(
    std::uint16_t playerHandle,
    const Protocol::TW2012::ZoneCharacterLoginKey& login) {
    using namespace Protocol::TW2012;

    {
        std::scoped_lock lock(transferMutex_);
        if (pendingTransfers_.find(playerHandle) != pendingTransfers_.end()) {
            return Result<CharacterTransferResult>::Failure(
                "duplicate retail WM character transfer player handle");
        }
        pendingTransfers_.insert(playerHandle);
        transferFrames_.erase(playerHandle);
    }

    const auto fail = [this, playerHandle](std::string error) {
        ClearTransfer(playerHandle);
        return Result<CharacterTransferResult>::Failure(std::move(error));
    };

    const ZoneRouteHeader initialRoute{
        .playerHandle = playerHandle,
        .registrationNumber = 0xFFFFFFFFU,
    };
    const auto loginBytes = EncodeZoneCharacterLoginKey(login);
    auto channel = SendGameplayFrame(Protocol::Frame{
        kCharacterRegisterNumberRequest.wire,
        EncodeRoutedZonePayload(initialRoute, loginBytes)});
    if (!channel.ok()) return fail(channel.error());

    LogMid("XFER player=" + std::to_string(playerHandle) +
        " TX 0x104B channel=" + std::to_string(channel.value() + 1));

    CharacterRegisterNumberAck registration;
    for (;;) {
        auto frame = WaitTransferFrame(playerHandle);
        if (!frame.ok()) return fail(frame.error());

        LogMid("XFER player=" + std::to_string(playerHandle) +
            " RX 0x" + OpcodeText(frame.value().opcode));
        if (frame.value().opcode != kCharacterRegisterNumberAck.wire) {
            LogMid("XFER player=" + std::to_string(playerHandle) +
                " routed pre-104C opcode 0x" + OpcodeText(frame.value().opcode) +
                " observed; waiting for 0x104C");
            continue;
        }

        auto routed = DecodeRoutedZonePayload(
            frame.value().payload, kCharacterRegisterNumberAckSize);
        if (!routed.ok()) return fail(routed.error());
        if (routed.value().route.playerHandle != playerHandle) {
            return fail("retail WM 0x104C player handle mismatch");
        }
        auto decoded = DecodeCharacterRegisterNumberAck(routed.value().body);
        if (!decoded.ok()) return fail(decoded.error());
        if (decoded.value().login.characterId != login.characterId ||
            decoded.value().login.worldManagerHandle != login.worldManagerHandle) {
            return fail("retail WM 0x104C login key mismatch");
        }
        if (decoded.value().userRegistrationNumber == 0xFFFFFFFFU ||
            decoded.value().characterRegistrationNumber == 0xFFFFFFFFU) {
            return fail("retail WM returned invalid registration number");
        }
        registration = decoded.value();
        break;
    }

    const ZoneRouteHeader characterRoute{
        .playerHandle = playerHandle,
        .registrationNumber = registration.characterRegistrationNumber,
    };
    channel = SendGameplayFrame(Protocol::Frame{
        kZoneCharacterDataRequest.wire,
        EncodeRoutedZonePayload(characterRoute, loginBytes)});
    if (!channel.ok()) return fail(channel.error());

    LogMid("XFER player=" + std::to_string(playerHandle) +
        " TX 0x101C channel=" + std::to_string(channel.value() + 1) +
        " charReg=" + std::to_string(registration.characterRegistrationNumber));

    std::optional<CharacterBaseData> base;
    std::optional<CharacterShapeData> shape;
    std::vector<RoutedCharacterItemCommand> itemCommands;
    std::size_t extraStateFrames = 0;

    for (;;) {
        auto frame = WaitTransferFrame(playerHandle);
        if (!frame.ok()) return fail(frame.error());

        LogMid("XFER player=" + std::to_string(playerHandle) +
            " RX state 0x" + OpcodeText(frame.value().opcode) +
            " payload=" + std::to_string(frame.value().payload.size()));

        if (frame.value().opcode == kZoneCharacterBaseCommand.wire) {
            auto routed = DecodeRoutedZonePayload(frame.value().payload, kCharacterBaseDataSize);
            if (!routed.ok()) return fail(routed.error());
            if (routed.value().route.playerHandle != playerHandle ||
                routed.value().route.registrationNumber !=
                    registration.characterRegistrationNumber) {
                return fail("retail WM 0x101F route mismatch");
            }
            auto decoded = DecodeCharacterBaseData(routed.value().body);
            if (!decoded.ok()) return fail(decoded.error());
            if (decoded.value().characterRegistrationNumber !=
                registration.characterRegistrationNumber) {
                return fail("retail WM 0x101F charReg mismatch");
            }
            if (decoded.value().characterId != login.characterId) {
                return fail("retail WM 0x101F character ID mismatch");
            }
            base = decoded.value();
            continue;
        }

        if (frame.value().opcode == kZoneCharacterShapeCommand.wire) {
            auto routed = DecodeRoutedZonePayload(frame.value().payload, kCharacterShapeDataSize);
            if (!routed.ok()) return fail(routed.error());
            if (routed.value().route.playerHandle != playerHandle ||
                routed.value().route.registrationNumber !=
                    registration.characterRegistrationNumber) {
                return fail("retail WM 0x1020 route mismatch");
            }
            auto decoded = DecodeCharacterShapeData(routed.value().body);
            if (!decoded.ok()) return fail(decoded.error());
            shape = decoded.value();
            continue;
        }

        if (frame.value().opcode == kCharacterZoneItemCommand.wire) {
            auto decoded = DecodeRoutedCharacterItemCommand(frame.value().payload);
            if (!decoded.ok()) return fail(decoded.error());
            if (decoded.value().route.playerHandle != playerHandle ||
                decoded.value().route.registrationNumber !=
                    registration.characterRegistrationNumber) {
                return fail("retail WM 0x102E item route mismatch");
            }
            LogMid("XFER player=" + std::to_string(playerHandle) +
                " retained 0x102E items=" + std::to_string(decoded.value().items.size()));
            itemCommands.push_back(std::move(decoded).value());
            continue;
        }

        if (frame.value().opcode == kZoneCharacterDataAck.wire) {
            auto routed = DecodeRoutedZonePayload(frame.value().payload, 2);
            if (!routed.ok()) return fail(routed.error());
            if (routed.value().route.playerHandle != playerHandle ||
                routed.value().route.registrationNumber !=
                    registration.characterRegistrationNumber) {
                return fail("retail WM 0x101D route mismatch");
            }
            auto decoded = DecodeZoneCharacterDataAck(routed.value().body);
            if (!decoded.ok()) return fail(decoded.error());
            if (decoded.value() != login.worldManagerHandle) {
                return fail("retail WM 0x101D world-manager handle mismatch");
            }
            if (!base.has_value() || !shape.has_value()) {
                return fail("retail WM sent 0x101D before required BASE/SHAPE");
            }

            CharacterTransferResult result;
            result.registration = registration;
            result.state.base = *base;
            result.state.shape = *shape;
            result.worldManagerHandle = decoded.value();
            result.itemCommands = std::move(itemCommands);
            ClearTransfer(playerHandle);
            LogMid("XFER player=" + std::to_string(playerHandle) +
                " complete extra_state_frames=" + std::to_string(extraStateFrames) +
                " item_chunks=" + std::to_string(result.itemCommands.size()));
            return Result<CharacterTransferResult>::Success(std::move(result));
        }

        ++extraStateFrames;
        LogMid("XFER player=" + std::to_string(playerHandle) +
            " retail character-state opcode 0x" + OpcodeText(frame.value().opcode) +
            " accepted for handoff; serializer deferred");
    }
}

}
