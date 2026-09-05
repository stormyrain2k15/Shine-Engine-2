#include "TW2012/Login/WorldControlHub.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <thread>

namespace Shine::TW2012::Login {
namespace {
std::string HexGuid(ByteView guid) {
    std::ostringstream text;
    text << std::hex << std::uppercase << std::setfill('0');
    for (const auto byte : guid) {
        text << std::setw(2) << static_cast<unsigned>(byte);
    }
    return text.str();
}

bool IsHexGuid(std::string_view value) {
    if (value.size() != Protocol::TW2012::kWorldTransferGuidWidth * 2) return false;
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return (ch >= '0' && ch <= '9') ||
               (ch >= 'a' && ch <= 'f') ||
               (ch >= 'A' && ch <= 'F');
    });
}
}

WorldControlHub::WorldControlHub(std::string bindAddress,
                                 std::uint16_t port,
                                 WorldDirectory& worlds,
                                 DiagnosticSink diagnostics)
    : server_(std::move(bindAddress), port),
      worlds_(worlds),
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

bool WorldControlHub::PrepareTransfer(
    std::uint8_t worldId,
    std::uint32_t accountId,
    ByteView guid) {
    if (guid.size() != Protocol::TW2012::kWorldTransferGuidWidth) return false;

    std::shared_ptr<Channel> channel;
    {
        std::lock_guard lock(mutex_);
        const auto it = channels_.find(worldId);
        if (it == channels_.end()) return false;
        channel = it->second;
    }
    if (!channel->connection->IsOpen()) return false;

    const auto guidHex = HexGuid(guid);
    const std::string line = "TRANSFER " + std::to_string(accountId) + ' ' +
        guidHex + "\n";
    {
        std::lock_guard sendLock(channel->sendMutex);
        channel->connection->Send(ByteView(
            reinterpret_cast<const Byte*>(line.data()), line.size()));
    }
    if (!channel->connection->IsOpen()) return false;

    std::unique_lock readyLock(channel->readyMutex);
    const bool ready = channel->readyCv.wait_for(
        readyLock,
        std::chrono::seconds(2),
        [&]() {
            return channel->readyGuids.contains(guidHex) || !channel->connection->IsOpen();
        });
    if (!ready || !channel->connection->IsOpen()) return false;
    channel->readyGuids.erase(guidHex);

    Log("prepared transfer world=" + std::to_string(worldId) +
        " account=" + std::to_string(accountId));
    return true;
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
        registered->readyCv.notify_all();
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
        std::istringstream input(line);
        std::string command;
        std::string guidHex;
        std::string extra;
        if (!(input >> command >> guidHex) || (input >> extra) ||
            command != "READY" || !IsHexGuid(guidHex)) {
            Log("invalid world control line after registration");
            return false;
        }
        {
            std::lock_guard readyLock(registered->readyMutex);
            registered->readyGuids.insert(guidHex);
        }
        registered->readyCv.notify_all();
        return true;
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
