            " source=" + (worldDataRoot / "Field.txt").string() +
            "; retail 0x180F advertisement unchanged");
    }

    const auto heroRoot = std::filesystem::path(config_.shnDataRoot);
    auto gateMaps = GateMapCatalog::Load(heroRoot / "MapInfo.shn");
    if (!gateMaps.ok()) {
        Log("Gate MapInfo unavailable: " + gateMaps.error() +
            "; ordinary Gate travel UI disabled");
    } else {
        gateMaps_ = std::make_unique<GateMapCatalog>(std::move(gateMaps).value());
        Log("Gate MapInfo loaded maps=" + std::to_string(gateMaps_->size()) +
            " source=" + (heroRoot / "MapInfo.shn").string());
    }

    auto gateStrings = LoadGateUiStrings(heroRoot);
    if (!gateStrings.ok()) {
        Log("Gate UI strings unavailable: " + gateStrings.error() +
            "; ordinary Gate travel UI disabled");
    } else {
        gateUiStrings_ = std::move(gateStrings).value();
        Log("Gate UI strings loaded from Hero/Script MenuString.txt + ETC.txt");
    }

    std::vector<Protocol::TW2012::MidMapInfo> midMaps;
    auto midCatalog = LoadMidMapCatalog(worldDataRoot / "Field.txt", "Fiesta");
    if (!midCatalog.ok()) {
        Log("MID Field catalog unavailable: " + midCatalog.error() +
            "; WMS bootstrap will answer only the proven empty set");
    } else {
        midMaps = std::move(midCatalog).value();
        Log("MID Field catalog loaded maps=" + std::to_string(midMaps.size()) +
            " nation=Fiesta source=" + (worldDataRoot / "Field.txt").string());
    }

    worldManagerBootstrap_ =
        std::make_unique<WorldManagerBootstrapClient>(config_, std::move(midMaps));
    worldManagerBootstrap_->Start();

    for (;;) {
        auto accepted = playerServer_.Accept();
        if (!accepted.ok()) {
            Log("player accept failed: " + accepted.error());
            continue;
        }

        std::thread([this, connection = std::move(accepted).value()]() mutable {
            ServePlayer(std::move(connection));
        }).detach();
    }
}

void Server::ServePlayer(std::unique_ptr<Net::TcpConnection> connection) {
    using namespace Protocol::TW2012;

    const auto xorPosition = MakeXorPosition();
    PlayerSession session(xorPosition);
    NpcInteractionState npcInteraction;
    std::optional<GatePrompt> gatePrompt;
    std::optional<std::string> pendingSameZoneMap;
    std::string activeMap;
    std::uint16_t activePlayerHandle{};
    std::uint8_t activePlayerLevel{};
    std::unique_ptr<PlayerInventoryState> inventoryState;
    std::uint16_t nextItemLockIndex{1U};
    bool worldPopulationSent = false;
    std::vector<VisibleWorldEntity> visibleEntities;
    Log("player connected; sending SEED_ACK");

    auto beginSameZoneGateLink = [&](const GateLinkCandidate& destination) -> bool {
        if (!gateMaps_) {
            Log("GATE LINK SAME rejected: MapInfo catalog unavailable");
            return false;
        }
        auto linkFrame = BuildGateLinkSameFrame(destination, *gateMaps_);
        if (!linkFrame.ok()) {
            Log("GATE LINK SAME build failed: " + linkFrame.error());
            return false;
        }
        auto encoded = Protocol::EncodeFrame(linkFrame.value());
        if (!encoded.ok()) {
            Log("GATE LINK SAME frame encode failed: " + encoded.error());
            return false;
        }

        connection->Send(encoded.value());
        if (!connection->IsOpen()) {
            Log("GATE LINK SAME send failed");
            return false;
        }

        pendingSameZoneMap = destination.link.mapClient;
        worldPopulationSent = false;
        visibleEntities.clear();
        npcInteraction.Clear();
        gatePrompt.reset();
        Log("SERVER TX 0x1809 NC_MAP_LINKSAME_CMD map=" + destination.link.mapClient +
            " x=" + std::to_string(destination.link.x) +
            " y=" + std::to_string(destination.link.y) +
            "; awaiting client 0x1803 before destination population; persistence=deferred");
        return true;
    };

    auto started = session.Start();
    if (!started.ok()) {
        Log("player session start failed: " + started.error());
        connection->Close();
        Log("player disconnected");
        return;
    }

    auto seedAck = Protocol::DecodeFrame(started.value());
