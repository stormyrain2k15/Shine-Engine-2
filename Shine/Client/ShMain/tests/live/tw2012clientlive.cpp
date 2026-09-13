#include "accountframework.h"
#include "charselectframework.h"
#include "GameFrameWork.h"
#include "launchoptions.h"
#include "loginworldnetframework.h"
#include "twloginidentity.h"
#include "zoneloginnetframework.h"
#include "live/tw2012shnchecksum.h"

#include "Net/TcpClient.h"
#include "Net/TcpConnection.h"
#include "Net/WinSockRuntime.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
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

struct LiveZoneReady {
    std::unique_ptr<Shine::Net::TcpConnection> connection;
    std::shared_ptr<Net> zoneNet;
    Shine::Protocol::TW2012::MapLoginAck mapLogin;
};

struct LiveGameReady {
    std::unique_ptr<GameFrameWork> framework;
};

struct LiveZoneBootstrap {
    std::uint16_t opcode{};
    std::size_t payloadSize{};
};

struct LiveTargetRoundTrip {
    std::uint16_t requestedHandle{};
    ClientTargetInfo target{};
};

Shine::Result<LiveZoneBootstrap> RunZoneWorldBootstrap(
    LiveGameReady& gameReady,
    LiveZoneReady& zoneReady);
Shine::Result<LiveTargetRoundTrip> RunZoneTargetRoundTrip(
    LiveGameReady& gameReady,
    LiveZoneReady& zoneReady);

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

        framework.ProcessNetMsg(Shine::ByteView(buffer.data(), received.value()));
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

        framework.ProcessNetMsg(Shine::ByteView(buffer.data(), received.value()));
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

        framework.ProcessNetMsg(Shine::ByteView(buffer.data(), received.value()));
    }
}

Shine::Result<LiveZoneReady> RunZone(
    const ZoneTransfer& transfer,
    Shine::ByteVector checksum) {
    auto connected = Shine::Net::ConnectTcp(transfer.host, transfer.port);
    if (!connected.ok()) {
        return Shine::Result<LiveZoneReady>::Failure(
            "TW2012 Zone connect failed: " + connected.error());
    }

    auto connection = std::move(connected).value();
    auto* connectionPtr = connection.get();
    auto zoneNet = std::make_shared<Net>([connectionPtr](Shine::ByteView bytes) {
        connectionPtr->Send(bytes);
    });
    ZoneLoginNetFrameWork framework(
        transfer,
        std::move(checksum),
        zoneNet);
    framework.OnConnected();

    std::array<Shine::Byte, 4096> buffer{};
    for (;;) {
        if (framework.state() == ZoneLoginState::Failed) {
            return Shine::Result<LiveZoneReady>::Failure(framework.error());
        }

        if (framework.state() == ZoneLoginState::MapLoginCompleteSent) {
            if (!framework.mapLogin().has_value()) {
                return Shine::Result<LiveZoneReady>::Failure(
                    "TW2012 Zone reached MAP_LOGINCOMPLETE without MAP_LOGIN_ACK data");
            }

            LiveZoneReady ready;
            ready.connection = std::move(connection);
            ready.zoneNet = std::move(zoneNet);
            ready.mapLogin = *framework.mapLogin();
            return Shine::Result<LiveZoneReady>::Success(std::move(ready));
        }

        auto received = connection->Receive(
            Shine::MutableByteView(buffer.data(), buffer.size()));
        if (!received.ok()) {
            return Shine::Result<LiveZoneReady>::Failure(
                "TW2012 Zone receive failed: " + received.error());
        }
        if (received.value() == 0) {
            return Shine::Result<LiveZoneReady>::Failure(
                "TW2012 Zone disconnected before MAP_LOGINCOMPLETE");
        }

        framework.ProcessNetMsg(Shine::ByteView(buffer.data(), received.value()));
    }
}

Shine::Result<LiveGameReady> RunGameHandoff(
    LiveWorldSession& worldSession,
    LiveZoneReady& zoneReady) {
    if (!worldSession.connection || !worldSession.worldMgrNet) {
        return Shine::Result<LiveGameReady>::Failure(
            "TW2012 GameFrameWork handoff has no retained WorldManager session");
    }
    if (!zoneReady.connection || !zoneReady.zoneNet) {
        return Shine::Result<LiveGameReady>::Failure(
            "TW2012 GameFrameWork handoff has no retained Zone session");
    }

    auto game = std::make_unique<GameFrameWork>(
        zoneReady.zoneNet,
        worldSession.worldMgrNet,
        zoneReady.mapLogin,
        std::move(worldSession.deferredWorldFrames));
    if (game->state() == GameFrameWorkState::Failed) {
        return Shine::Result<LiveGameReady>::Failure(game->error());
    }
    if (!game->RequestPostHandoffWorldOptions()) {
        return Shine::Result<LiveGameReady>::Failure(
            game->error().empty()
                ? "TW2012 GameFrameWork could not start post-handoff WorldManager options"
                : game->error());
    }

    std::array<Shine::Byte, 4096> buffer{};
    for (;;) {
        if (game->state() == GameFrameWorkState::Failed) {
            return Shine::Result<LiveGameReady>::Failure(game->error());
        }
        if (game->postHandoffWorldOptionsComplete()) {
            return Shine::Result<LiveGameReady>::Success(
                LiveGameReady{std::move(game)});
        }

        auto received = worldSession.connection->Receive(
            Shine::MutableByteView(buffer.data(), buffer.size()));
        if (!received.ok()) {
            return Shine::Result<LiveGameReady>::Failure(
                "TW2012 WorldManager receive failed during GameFrameWork handoff: " +
                received.error());
        }
        if (received.value() == 0) {
            return Shine::Result<LiveGameReady>::Failure(
                "TW2012 WorldManager disconnected before post-handoff options completed");
        }

        game->ProcessWorldMgrNetMsg(Shine::ByteView(buffer.data(), received.value()));
    }
}

Shine::Result<LiveZoneBootstrap> RunZoneWorldBootstrap(
    LiveGameReady& gameReady,
    LiveZoneReady& zoneReady) {
    if (!gameReady.framework) {
        return Shine::Result<LiveZoneBootstrap>::Failure(
            "TW2012 Zone world bootstrap has no GameFrameWork");
    }
    if (!zoneReady.connection || !zoneReady.zoneNet) {
        return Shine::Result<LiveZoneBootstrap>::Failure(
            "TW2012 Zone world bootstrap has no retained Zone session");
    }

    std::array<Shine::Byte, 4096> buffer{};
    for (;;) {
        if (gameReady.framework->state() == GameFrameWorkState::Failed) {
            return Shine::Result<LiveZoneBootstrap>::Failure(gameReady.framework->error());
        }

        if (const auto* population = gameReady.framework->firstWorldPopulationFrame()) {
            if (population->payload.empty()) {
                return Shine::Result<LiveZoneBootstrap>::Failure(
                    "TW2012 0x1C09 world-population payload is empty");
            }
            return Shine::Result<LiveZoneBootstrap>::Success(
                LiveZoneBootstrap{population->opcode, population->payload.size()});
        }

        auto received = zoneReady.connection->Receive(
            Shine::MutableByteView(buffer.data(), buffer.size()));
        if (!received.ok()) {
            return Shine::Result<LiveZoneBootstrap>::Failure(
                "TW2012 Zone receive failed during world bootstrap: " + received.error());
        }
        if (received.value() == 0) {
            return Shine::Result<LiveZoneBootstrap>::Failure(
                "TW2012 Zone disconnected before first 0x1C09 world-population frame");
        }

        gameReady.framework->ProcessZoneNetMsg(
            Shine::ByteView(buffer.data(), received.value()));
    }
}

Shine::Result<LiveTargetRoundTrip> RunZoneTargetRoundTrip(
    LiveGameReady& gameReady,
    LiveZoneReady& zoneReady) {
    if (!gameReady.framework) {
        return Shine::Result<LiveTargetRoundTrip>::Failure(
            "TW2012 Zone target round-trip has no GameFrameWork");
    }
    if (!zoneReady.connection || !zoneReady.zoneNet) {
        return Shine::Result<LiveTargetRoundTrip>::Failure(
            "TW2012 Zone target round-trip has no retained Zone session");
    }

    std::uint16_t requestedHandle = 0U;
    for (const auto& mob : gameReady.framework->visibleMobs()) {
        if (mob.handle != 0U && mob.handle != 0xFFFFU) {
            requestedHandle = mob.handle;
            break;
        }
    }
    if (requestedHandle == 0U) {
        return Shine::Result<LiveTargetRoundTrip>::Failure(
            "TW2012 world population contains no targetable visible handle");
    }

    if (!gameReady.framework->RequestTarget(requestedHandle)) {
        return Shine::Result<LiveTargetRoundTrip>::Failure(
            gameReady.framework->error().empty()
                ? "TW2012 GameFrameWork rejected visible target request"
                : gameReady.framework->error());
    }

    std::array<Shine::Byte, 4096> buffer{};
    for (;;) {
        if (gameReady.framework->state() == GameFrameWorkState::Failed) {
            return Shine::Result<LiveTargetRoundTrip>::Failure(gameReady.framework->error());
        }

        if (gameReady.framework->targetInfo().has_value()) {
            const auto target = *gameReady.framework->targetInfo();
            if (target.handle != requestedHandle) {
                return Shine::Result<LiveTargetRoundTrip>::Failure(
                    "TW2012 0x2402 target-info handle does not match requested visible handle");
            }
            return Shine::Result<LiveTargetRoundTrip>::Success(
                LiveTargetRoundTrip{requestedHandle, target});
        }

        auto received = zoneReady.connection->Receive(
            Shine::MutableByteView(buffer.data(), buffer.size()));
        if (!received.ok()) {
            return Shine::Result<LiveTargetRoundTrip>::Failure(
                "TW2012 Zone receive failed during target round-trip: " + received.error());
        }
        if (received.value() == 0) {
            return Shine::Result<LiveTargetRoundTrip>::Failure(
                "TW2012 Zone disconnected before 0x2402 target-info reply");
        }

        gameReady.framework->ProcessZoneNetMsg(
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

    const char* dataRoot = std::getenv("TW2012_DATA_ROOT");
    if (!dataRoot || !*dataRoot) {
        std::cerr << "TW2012_DATA_ROOT must point to the directory containing the TW2012 protected SHN files\n";
        return 2;
    }

    const auto checksum = BuildTw2012ShnChecksumBlock(dataRoot);
    if (!checksum.ok()) {
        std::cerr << checksum.error() << '\n';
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

        auto zoneReady = RunZone(zoneTransfer.value(), checksum.value());
        if (!zoneReady.ok()) {
            std::cerr << zoneReady.error() << '\n';
            return 1;
        }

        auto gameReady = RunGameHandoff(worldSession.value(), zoneReady.value());
        if (!gameReady.ok()) {
            std::cerr << gameReady.error() << '\n';
            return 1;
        }

        const auto zoneBootstrap = RunZoneWorldBootstrap(gameReady.value(), zoneReady.value());
        if (!zoneBootstrap.ok()) {
            std::cerr << zoneBootstrap.error() << '\n';
            return 1;
        }

        const auto targetRoundTrip = RunZoneTargetRoundTrip(gameReady.value(), zoneReady.value());
        if (!targetRoundTrip.ok()) {
            std::cerr << targetRoundTrip.error() << '\n';
            return 1;
        }

        std::cout << "TW2012_CLIENT_LIVE=WORLD_STREAM_STARTED\n";
        std::cout << "character_handle=" << zoneReady.value().mapLogin.characterHandle << '\n';
        std::cout << "zone_x=" << zoneReady.value().mapLogin.x << '\n';
        std::cout << "zone_y=" << zoneReady.value().mapLogin.y << '\n';
        std::cout << "post_handoff_world_options=complete\n";
        std::cout << "zone_bootstrap_opcode=0x" << std::hex << zoneBootstrap.value().opcode
                  << std::dec << '\n';
        std::cout << "zone_bootstrap_payload=" << zoneBootstrap.value().payloadSize << '\n';
        std::cout << "visible_mobs=" << gameReady.value().framework->visibleMobs().size() << '\n';
        std::cout << "target_round_trip=complete\n";
        std::cout << "target_handle=" << targetRoundTrip.value().target.handle << '\n';
        std::cout << "target_hp=" << targetRoundTrip.value().target.currentHp << '/'
                  << targetRoundTrip.value().target.maxHp << '\n';
        std::cout << "target_sp=" << targetRoundTrip.value().target.currentSp << '/'
                  << targetRoundTrip.value().target.maxSp << '\n';
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << '\n';
        return 1;
    }

    return 0;
}
