#include "TW2012/Login/Server.h"

#include "Protocol/TW2012/ClientRequestTrace.h"
#include "Protocol/TW2012/TW2012InboundFrameStream.h"
#include "Protocol/TW2012/XorCipher.h"
#include "TW2012/Login/Session.h"

#include <array>
#include <iostream>
#include <random>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace Shine::TW2012::Login {
WorldDirectory Server::BuildWorldDirectory(const Config& config) {
    std::vector<Protocol::TW2012::WorldEntry> worlds;
    worlds.reserve(config.worlds.size());
    for (const auto& world : config.worlds) {
        worlds.push_back(Protocol::TW2012::WorldEntry{
            world.id,
            world.name,
            static_cast<Protocol::TW2012::WorldStatus>(world.status)});
    }
    return WorldDirectory(std::move(worlds));
}

std::uint16_t Server::MakeXorPosition() {
    thread_local std::mt19937 generator(std::random_device{}());
    std::uniform_int_distribution<unsigned> distribution(
        0, static_cast<unsigned>(Protocol::TW2012::XorCipher::kTableSize - 1));
    return static_cast<std::uint16_t>(distribution(generator));
}

std::uint16_t Server::AllocateClientHandle() {
    for (;;) {
        const auto value = nextClientHandle_.fetch_add(1);
        const auto handle = static_cast<std::uint16_t>(value & 0xFFFFU);
        if (handle != 0xFFFFU) return handle;
    }
}

Server::Server(const Config& config, IAccountRepository& accounts)
    : accounts_(accounts),
      worlds_(BuildWorldDirectory(config)),
      worldS2S_(
          config.worldBindAddress,
          config.worldPort,
          [this](const std::string& message) { Log(message); },
          [this](std::uint8_t worldId, std::uint16_t currentUsers, std::uint16_t maxUsers) {
              if (!worlds_.ApplyUserCount(worldId, currentUsers, maxUsers)) {
                  Log("native WM user count for unconfigured world=" + std::to_string(worldId));
              }
          }),
      worldControl_(
          config.controlBindAddress,
          config.controlPort,
          worlds_,
          [this](std::uint8_t worldId,
                 std::uint16_t clientHandle,
                 std::uint32_t userNo,
                 std::string_view userId) {
              return worldS2S_.PrepareTransfer(worldId, clientHandle, userNo, userId);
          },
          [this](std::uint8_t worldId,
                 std::uint16_t clientHandle,
                 std::uint32_t userNo,
                 std::string_view userId,
                 std::string_view spawnApps) {
              return worldS2S_.PrepareAraTransfer(
                  worldId,
                  clientHandle,
                  userNo,
                  userId,
                  spawnApps);
          },
          [this](const std::string& message) { Log(message); }),
      server_(config.bindAddress, config.port) {}

void Server::Run() {
    std::thread([this]() { worldS2S_.Run(); }).detach();
    std::thread([this]() { worldControl_.Run(); }).detach();
    Log("accepting TW2012 player connections");
    for (;;) {
        auto accepted = server_.Accept();
        if (!accepted.ok()) {
            Log(accepted.error());
            continue;
        }

        std::thread([this, connection = std::move(accepted).value()]() mutable {
            Serve(std::move(connection));
        }).detach();
    }
}

void Server::Serve(std::unique_ptr<Net::TcpConnection> connection) {
    try {
        const auto xorPosition = MakeXorPosition();
        const auto clientHandle = AllocateClientHandle();
        Protocol::TW2012::TW2012InboundFrameStream inbound(xorPosition);
        Session session(
            *connection,
            accounts_,
            worlds_,
            xorPosition,
            [this](const std::string& message) { Log(message); },
            &worldControl_,
            clientHandle);

        session.OnConnected();
        if (!connection->IsOpen()) return;

        std::array<Byte, 4096> receiveBuffer{};
        while (connection->IsOpen()) {
            auto received = connection->Receive(receiveBuffer);
            if (!received.ok()) {
                Log(received.error());
                break;
            }
            if (received.value() == 0) break;

            const ByteView raw(receiveBuffer.data(), received.value());
            Log(Protocol::TW2012::FormatClientRawTrace(raw));
            session.OnTransportBytesReceived(received.value());

            auto decoded = inbound.Push(raw);
            if (!decoded.ok()) {
                Log("protocol receive error: " + decoded.error());
                connection->Close();
                break;
            }

            for (const auto& frame : decoded.value()) {
                session.OnFrame(frame);
                if (!connection->IsOpen()) break;
            }
        }
    } catch (const std::exception& ex) {
        Log(std::string("session error: ") + ex.what());
        connection->Close();
    }
}

void Server::Log(const std::string& message) {
    std::scoped_lock lock(logMutex_);
    std::cout << "[tw2012-login] " << message << '\n' << std::flush;
}
}
