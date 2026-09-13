#include "accountframework.h"
#include "charselectframework.h"
#include "launchoptions.h"
#include "loginworldnetframework.h"
#include "twloginidentity.h"

#include "Net/TcpClient.h"
#include "Net/TcpConnection.h"
#include "Net/WinSockRuntime.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct LiveWorldSession {
    std::unique_ptr<Shine::Net::TcpConnection> connection;
    std::shared_ptr<Net> worldMgrNet;
    std::uint16_t sessionHandle{};
    ClientGameTime gameTime{};
    std::vector<ClientAvatarInfo> avatars;
    std::vector<Shine::Protocol::Frame> deferredWorldFrames;
};

Shine::Result<WorldTransfer> RunLogin(
    const LaunchOptions& options,
    const Shine::Protocol::TW2012::TwLoginIdentity& identity) {
    auto connected = Shine::Net::ConnectTcp(options.loginHost, options.loginPort);
    if (!connected.ok()) {
        return Shine::Result<WorldTransfer>::Failure(
            "TW2012 Login connect failed: " + connected.error());
    }

    auto connection = std::move(connected).value();
    AccountFrameWork framework([&connection](Shine::ByteView bytes) {
        connection->Send(bytes);
    });
    framework.OnConnected();

    bool loginSubmitted = false;
    bool worldSelected = false;
    std::array<Shine::Byte, 4096> buffer{};

    for (;;) {
        if (framework.state() == AccountState::Failed) {
            return Shine::Result<WorldTransfer>::Failure(framework.error());
        }

        if (framework.state() == AccountState::ReadyForLogin && !loginSubmitted) {
            loginSubmitted = true;
            if (!framework.TryUserLogin(identity)) {
                return Shine::Result<WorldTransfer>::Failure(framework.error());
            }
        }

        if (framework.state() == AccountState::WorldSelect && !worldSelected) {
            if (framework.worlds().empty()) {
                return Shine::Result<WorldTransfer>::Failure(
                    "TW2012 Login returned an empty world list");
            }

            worldSelected = true;
            if (!framework.WorldSelectOk(framework.worlds().front().id)) {
                return Shine::Result<WorldTransfer>::Failure(framework.error());
            }
        }

        if (framework.state() == AccountState::WorldTransferReady) {
            if (!framework.worldTransfer().has_value()) {
                return Shine::Result<WorldTransfer>::Failure(
                    "TW2012 Login reached transfer-ready without transfer data");
            }
            return Shine::Result<WorldTransfer>::Success(*framework.worldTransfer());
        }

        auto received = connection->Receive(Shine::MutableByteView(buffer.data(), buffer.size()));
        if (!received.ok()) {
            return Shine::Result<WorldTransfer>::Failure(
                "TW2012 Login receive failed: " + received.error());
        }
        if (received.value() == 0) {
            return Shine::Result<WorldTransfer>::Failure(
                "TW2012 Login disconnected before world transfer");
        }

        framework.ProcessNetMsg(
            Shine::ByteView(buffer.data(), received.value()));
    }
}

Shine::Result<LiveWorldSession> RunWorldManager(const WorldTransfer& transfer) {
    auto connected = Shine::Net::ConnectTcp(transfer.host, transfer.port);
    if (!connected.ok()) {
        return Shine::Result<LiveWorldSession>::Failure(
            "TW2012 WorldManager connect failed: " + connected.error());
    }

    auto connection = std::move(connected).value();
    auto* connectionPtr = connection.get();
    auto worldMgrNet = std::make_shared<Net>([connectionPtr](Shine::ByteView bytes) {
        connectionPtr->Send(bytes);
    });
    LoginWorldNetFrameWork framework(transfer, worldMgrNet);
    framework.OnConnected();

    std::array<Shine::Byte, 4096> buffer{};
    for (;;) {
        if (framework.state() == LoginWorldState::Failed) {
            return Shine::Result<LiveWorldSession>::Failure(framework.error());
        }

        if (framework.state() == LoginWorldState::CharacterSelect) {
            if (!framework.gameTime().has_value()) {
                return Shine::Result<LiveWorldSession>::Failure(
                    "TW2012 WorldManager reached CharacterSelect without GameTime");
            }

            LiveWorldSession ready;
            ready.connection = std::move(connection);
            ready.worldMgrNet = std::move(worldMgrNet);
            ready.sessionHandle = framework.sessionHandle();
            ready.gameTime = *framework.gameTime();
            ready.avatars = framework.avatars();
            return Shine::Result<LiveWorldSession>::Success(std::move(ready));
        }

        auto received = connection->Receive(Shine::MutableByteView(buffer.data(), buffer.size()));
        if (!received.ok()) {
            return Shine::Result<LiveWorldSession>::Failure(
                "TW2012 WorldManager receive failed: " + received.error());
        }
        if (received.value() == 0) {
            return Shine::Result<LiveWorldSession>::Failure(
                "TW2012 WorldManager disconnected before CharacterSelect");
        }

        framework.ProcessNetMsg(
            Shine::ByteView(buffer.data(), received.value()));
    }
}

Shine::Result<ZoneTransfer> RunCharacterSelect(LiveWorldSession& session) {
    if (!session.connection || !session.worldMgrNet) {
        return Shine::Result<ZoneTransfer>::Failure(
            "TW2012 character selection has no retained WorldManager session");
    }
    if (session.avatars.empty()) {
        return Shine::Result<ZoneTransfer>::Failure(
            "TW2012 WorldManager returned no selectable avatars");
    }

    CharSelectFrameWork framework(
        session.worldMgrNet,
        session.sessionHandle,
        session.avatars);
    if (framework.state() == CharSelectState::Failed) {
        return Shine::Result<ZoneTransfer>::Failure(framework.error());
    }

    if (!framework.SelectSlot(session.avatars.front().slot)) {
        return Shine::Result<ZoneTransfer>::Failure(framework.error());
    }

    std::array<Shine::Byte, 4096> buffer{};
    for (;;) {
        if (framework.state() == CharSelectState::Failed) {
            return Shine::Result<ZoneTransfer>::Failure(framework.error());
        }

        if (framework.state() == CharSelectState::ZoneTransferReady) {
            if (!framework.zoneTransfer().has_value()) {
                return Shine::Result<ZoneTransfer>::Failure(
                    "TW2012 character selection reached ZoneTransferReady without transfer data");
            }
            session.deferredWorldFrames = framework.deferredWorldFrames();
            return Shine::Result<ZoneTransfer>::Success(*framework.zoneTransfer());
        }

        auto received = session.connection->Receive(
            Shine::MutableByteView(buffer.data(), buffer.size()));
        if (!received.ok()) {
            return Shine::Result<ZoneTransfer>::Failure(
                "TW2012 WorldManager receive failed during character selection: " +
                received.error());
        }
        if (received.value() == 0) {
            return Shine::Result<ZoneTransfer>::Failure(
                "TW2012 WorldManager disconnected before Zone transfer");
        }

        framework.ProcessNetMsg(
            Shine::ByteView(buffer.data(), received.value()));
    }
}

int main(int argc, char** argv) {
    std::vector<std::string> args;
    args.reserve(static_cast<std::size_t>(argc));
    for (int i = 0; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }

    const auto options = ParseLaunchOptions(args);
    if (!options.ok()) {
        std::cerr << options.error() << '\n';
        return 2;
    }

    const auto identity = BuildTwLoginIdentity(options.value());
    if (!identity.ok()) {
        std::cerr << identity.error() << '\n';
        return 2;
    }

    try {
        Shine::Net::WinSockRuntime winsock;
        const auto transfer = RunLogin(options.value(), identity.value());
        if (!transfer.ok()) {
            std::cerr << transfer.error() << '\n';
            return 1;
        }

        auto worldSession = RunWorldManager(transfer.value());
        if (!worldSession.ok()) {
            std::cerr << worldSession.error() << '\n';
            return 1;
        }

        const auto zoneTransfer = RunCharacterSelect(worldSession.value());
        if (!zoneTransfer.ok()) {
            std::cerr << zoneTransfer.error() << '\n';
            return 1;
        }

        const auto& ready = worldSession.value();
        std::cout << "TW2012_CLIENT_LIVE=ZONE_TRANSFER_READY\n";
        std::cout << "session_handle=" << ready.sessionHandle << '\n';
        std::cout << "game_time="
                  << std::setfill('0') << std::setw(2)
                  << static_cast<unsigned>(ready.gameTime.hour) << ':'
                  << std::setw(2) << static_cast<unsigned>(ready.gameTime.minute) << ':'
                  << std::setw(2) << static_cast<unsigned>(ready.gameTime.second)
                  << std::setfill(' ') << '\n';
        std::cout << "avatars=" << ready.avatars.size() << '\n';
        std::cout << "selected_slot="
                  << static_cast<unsigned>(zoneTransfer.value().slot) << '\n';
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << '\n';
        return 1;
    }

    return 0;
}
