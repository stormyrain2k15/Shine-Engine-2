                    " menu=" + std::to_string(entity->spawn.npcMenu ? 1 : 0) +
                    " role=" + entity->spawn.npcRole +
                    " arg0=" + entity->spawn.npcRoleArg0);

                if (entity->spawn.npcRole == "Gate") {
                    npcInteraction.Clear();
                    gatePrompt.reset();
                    if (!zoneContent_ || !gateMaps_ || !gateUiStrings_) {
                        Log("GATE UI unavailable: Zone content, MapInfo, or localized strings missing");
                        continue;
                    }

                    const auto links = zoneContent_->linksForArgument(entity->spawn.npcRoleArg0);
                    std::vector<GateLinkCandidate> candidates;
                    candidates.reserve(links.size());
                    for (std::size_t index = 0; index < links.size(); ++index) {
                        const auto& destination = links[index];
                        candidates.push_back(GateLinkCandidate{destination.link, destination.sameZone});
                        const auto& link = destination.link;
                        Log("GATE LINK destination=" + std::to_string(index + 1U) + '/' +
                            std::to_string(links.size()) +
                            " mapServer=" + link.mapServer +
                            " mapClient=" + link.mapClient +
                            " sameZone=" + std::to_string(destination.sameZone ? 1 : 0) +
                            " x=" + std::to_string(link.x) +
                            " y=" + std::to_string(link.y) +
                            " dir=" + std::to_string(link.direction) +
                            " level=" + std::to_string(link.levelFrom) + '-' +
                            std::to_string(link.levelTo) +
                            " partyField=" + std::to_string(link.party ? 1 : 0));
                    }

                    auto prompt = BuildGatePrompt(
                        entity->handle,
                        entity->spawn.x,
                        entity->spawn.y,
                        activePlayerLevel,
                        candidates,
                        *gateMaps_,
                        *gateUiStrings_);
                    if (!prompt.ok()) {
                        Log("GATE UI build failed argument=" + entity->spawn.npcRoleArg0 +
                            " error=" + prompt.error());
                        continue;
                    }
                    auto encoded = Protocol::EncodeFrame(prompt.value().frame);
                    if (!encoded.ok()) {
                        Log("GATE UI frame encode failed: " + encoded.error());
                        continue;
                    }

                    const auto kind = prompt.value().kind;
                    const auto destinationCount = prompt.value().destinations.size();
                    connection->Send(encoded.value());
                    if (!connection->IsOpen()) {
                        Log("GATE UI send failed");
                        continue;
                    }
                    gatePrompt = std::move(prompt).value();
                    if (kind == GatePromptKind::SingleConfirm) {
                        Log("SERVER TX 0x3C01 NC_MENU_SERVERMENU_REQ Gate confirm handle=" +
                            std::to_string(entity->handle) +
                            " destinations=" + std::to_string(destinationCount));
                    } else {
                        Log("SERVER TX 0x181F NC_MAP_MULTY_LINK_CMD Gate selection handle=" +
                            std::to_string(entity->handle) +
                            " destinations=" + std::to_string(destinationCount));
                    }
                    continue;
                }

                if (entity->spawn.npcMenu) {
                    npcInteraction.Begin(PendingNpcInteraction{
                        entity->handle,
                        entity->spawn.mobId,
                        entity->spawn.sourceName,
                        entity->spawn.npcRole,
                        entity->spawn.npcRoleArg0,
                    });
