#include "TW2012/Login/WorldControlHub.h"

#include <algorithm>
#include <array>
#include <sstream>
#include <thread>
#include <utility>

namespace Shine::TW2012::Login {

WorldControlHub::WorldControlHub(std::string bindAddress,
                                 std::uint16_t port,
                                 WorldDirectory& worlds,
                                 NativeTransferSink nativeTransfer,
                                 DiagnosticSink diagnostics)
    : WorldControlHub(
          std::move(bindAddress),
          port,
          worlds,
          std::move(nativeTransfer),
          {},
          std::move(diagnostics)) {}

WorldControlHub::WorldControlHub(std::string bindAddress,
                                 std::uint16_t port,
                                 WorldDirectory& worlds,
                                 NativeTransferSink nativeTransfer,
                                 AraNativeTransferSink araNativeTransfer,
                                 DiagnosticSink diagnostics)
    : server_(std::move(bindAddress), port),
      worlds_(worlds),
      nativeTransfer_(std::move(nativeTransfer)),
      araNativeTransfer_(std::move(araNativeTransfer)),
      diagnostics_(std::move(diagnostics)) {}

void WorldControlHub::Run() {
    Log("accepting Shine world-manager control connections");
    for (;;) {
        auto accepted = server_.Accept();
        if (!accepted.ok()) {
            Log("world control accept failed: " + accepted.error());
            continue;
        }
        std::shared_ptr<Net::TcpConnection> connection(std::move(accepted).value());
        std::thread([this, connection]() { Serve(connection); }).detach();
    }
}

std::optional<WorldEndpoint> WorldControlHub::FindWorld(std::uint8_t worldId) {
    std::lock_guard lock(mutex_);
    const auto it = channels_.find(worldId);
    if (it == channels_.end() || !it->second->connection->IsOpen()) return std::nullopt;
    return it->second->endpoint;
}

std::optional<ByteVector> WorldControlHub::PrepareTransfer(
    std::uint8_t worldId,
    std::uint16_t clientHandle,
    std::uint32_t userNo,
    std::string_view userId) {
    {
        std::lock_guard lock(mutex_);
        const auto it = channels_.find(worldId);
        if (it == channels_.end() || !it->second->connection->IsOpen()) return std::nullopt;
    }
    if (!nativeTransfer_) return std::nullopt;

    auto validation = nativeTransfer_(worldId, clientHandle, userNo, userId);
    if (validation) {
        Log("prepared native transfer world=" + std::to_string(worldId) +
            " userNo=" + std::to_string(userNo) +
            " clienthandle=" + std::to_string(clientHandle));
    }
    return validation;
}

std::optional<ByteVector> WorldControlHub::PrepareAraTransfer(
    std::uint8_t worldId,
    std::uint16_t clientHandle,
    std::uint32_t userNo,
    std::string_view userId,
    std::string_view spawnApps) {
    {
        std::lock_guard lock(mutex_);
        const auto it = channels_.find(worldId);
        if (it == channels_.end() || !it->second->connection->IsOpen()) return std::nullopt;
    }
    if (!araNativeTransfer_) return std::nullopt;

    auto validation = araNativeTransfer_(
        worldId,
        clientHandle,
        userNo,
        userId,
        spawnApps);
    if (validation) {
        Log("prepared Ara native transfer world=" + std::to_string(worldId) +
            " userNo=" + std::to_string(userNo) +
            " clienthandle=" + std::to_string(clientHandle) +
            " spawnapps=" + std::string(spawnApps));
    }
    return validation;
}

void WorldControlHub::Serve(std::shared_ptr<Net::TcpConnection> connection) {
    std::array<Byte, 1024> buffer{};
    std::string pending;
    std::shared_ptr<Channel> registered;

    while (connection->IsOpen()) {
        auto received = connection->Receive(buffer);
        if (!received.ok() || received.value() == 0) break;
        pending.append(reinterpret_cast<const char*>(buffer.data()), received.value());
        if (pending.size() > 4096) {
            Log("world control connection exceeded line buffer");
            break;
        }

        std::size_t newline = 0;
        while ((newline = pending.find('\n')) != std::string::npos) {
            std::string line = pending.substr(0, newline);
            pending.erase(0, newline + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!HandleLine(line, connection, registered)) {
                connection->Close();
                break;
            }
        }
    }

    if (registered) {
        worlds_.SetStatus(registered->endpoint.worldId, Protocol::TW2012::WorldStatus::Offline);
        std::lock_guard lock(mutex_);
        const auto it = channels_.find(registered->endpoint.worldId);
        if (it != channels_.end() && it->second == registered) {
            channels_.erase(it);
            Log("world manager disconnected id=" +
                std::to_string(registered->endpoint.worldId));
        }
    }
    connection->Close();
}

bool WorldControlHub::HandleLine(
    const std::string& line,
    const std::shared_ptr<Net::TcpConnection>& connection,
    std::shared_ptr<Channel>& registered) {
    if (registered) {
        Log("unexpected world control data after registration; native transfer uses Login-WM S2S");
        return false;
    }

    std::istringstream input(line);
    std::string command;
    unsigned worldId = 0;
    unsigned status = 0;
    std::string host;
    unsigned port = 0;
    std::string extra;
    if (!(input >> command >> worldId >> status >> host >> port) ||
        (input >> extra) || command != "REGISTER" || worldId > 255U ||
        status > 255U || port == 0 || port > 65535U || host.empty() ||
        host.size() > Protocol::TW2012::kWorldHostWidth) {
        Log("invalid world manager registration");
        return false;
    }
    if (!IsConfiguredWorld(static_cast<std::uint8_t>(worldId))) {
        Log("world manager attempted unconfigured world id=" + std::to_string(worldId));
        return false;
    }

    auto channel = std::make_shared<Channel>();
    channel->endpoint = WorldEndpoint{
        static_cast<std::uint8_t>(worldId),
        static_cast<Protocol::TW2012::WorldStatus>(status),
        host,
        static_cast<std::uint16_t>(port)};
    channel->connection = connection;

    {
        std::lock_guard lock(mutex_);
        channels_[channel->endpoint.worldId] = channel;
    }
    registered = channel;
    worlds_.SetStatus(channel->endpoint.worldId, channel->endpoint.status);
    Log("world manager registered id=" + std::to_string(worldId) +
        " status=" + std::to_string(status) +
        " player=" + host + ':' + std::to_string(port));
    return true;
}

bool WorldControlHub::IsConfiguredWorld(std::uint8_t worldId) const {
    const auto worlds = worlds_.snapshot();
    return std::any_of(worlds.begin(), worlds.end(),
        [worldId](const auto& world) { return world.id == worldId; });
}

void WorldControlHub::Log(const std::string& message) const {
    if (diagnostics_) diagnostics_(message);
}

}
