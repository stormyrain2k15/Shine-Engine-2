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

struct LiveCharacterSelect {
    std::uint16_t sessionHandle{};
    ClientGameTime gameTime{};
    std::vector<ClientAvatarInfo> avatars;
};

struct LiveWorldSession {
    std::unique_ptr<Shine::Net::TcpConnection> connection;
    std::shared_ptr<Net> worldMgrNet;
    std::uint16_t sessionHandle{};
    ClientGameTime gameTime{};
    std::vector<ClientAvatarInfo> avatars;
};

Shine::Result<ZoneTransfer> RunCharacterSelect(LiveWorldSession& session);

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

Shine::Result<LiveCharacterSelect> RunWorldManager(const WorldTransfer& transfer) {
    auto connected = Shine::Net::ConnectTcp(transfer.host, transfer.port);
    if (!connected.ok()) {
        return Shine::Result<LiveCharacterSelect>::Failure(
            "TW2012 WorldManager connect failed: " + connected.error());
    }

    auto connection = std::move(connected).value();
    LoginWorldNetFrameWork framework(transfer, [&connection](Shine::ByteView bytes) {
        connection->Send(bytes);
    });
    framework.OnConnected();

    std::array<Shine::Byte, 4096> buffer{};
    for (;;) {
        if (framework.state() == LoginWorldState::Failed) {
            return Shine::Result<LiveCharacterSelect>::Failure(framework.error());
        }

        if (framework.state() == LoginWorldState::CharacterSelect) {
            if (!framework.gameTime().has_value()) {
                return Shine::Result<LiveCharacterSelect>::Failure(
                    "TW2012 WorldManager reached CharacterSelect without GameTime");
            }

            LiveCharacterSelect ready;
            ready.sessionHandle = framework.sessionHandle();
            ready.gameTime = *framework.gameTime();
            ready.avatars = framework.avatars();
            return Shine::Result<LiveCharacterSelect>::Success(std::move(ready));
        }

        auto received = connection->Receive(Shine::MutableByteView(buffer.data(), buffer.size()));
        if (!received.ok()) {
            return Shine::Result<LiveCharacterSelect>::Failure(
                "TW2012 WorldManager receive failed: " + received.error());
        }
        if (received.value() == 0) {
            return Shine::Result<LiveCharacterSelect>::Failure(
                "TW2012 WorldManager disconnected before CharacterSelect");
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

        const auto characterSelect = RunWorldManager(transfer.value());
        if (!characterSelect.ok()) {
            std::cerr << characterSelect.error() << '\n';
            return 1;
        }

        const auto& ready = characterSelect.value();
        LiveWorldSession session;
        session.sessionHandle = ready.sessionHandle;
        session.gameTime = ready.gameTime;
        session.avatars = ready.avatars;

        const auto zoneTransfer = RunCharacterSelect(session);
        if (!zoneTransfer.ok()) {
            std::cerr << zoneTransfer.error() << '\n';
            return 1;
        }

        std::cout << "TW2012_CLIENT_LIVE=CHARACTER_SELECT\n";
        std::cout << "session_handle=" << ready.sessionHandle << '\n';
        std::cout << "game_time="
                  << std::setfill('0') << std::setw(2)
                  << static_cast<unsigned>(ready.gameTime.hour) << ':'
                  << std::setw(2) << static_cast<unsigned>(ready.gameTime.minute) << ':'
                  << std::setw(2) << static_cast<unsigned>(ready.gameTime.second)
                  << std::setfill(' ') << '\n';
        std::cout << "avatars=" << ready.avatars.size() << '\n';
        for (const auto& avatar : ready.avatars) {
            std::cout << "slot=" << static_cast<unsigned>(avatar.slot)
                      << " char_no=" << avatar.charNo
                      << " name=" << avatar.name << '\n';
        }
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << '\n';
        return 1;
    }

    return 0;
}
