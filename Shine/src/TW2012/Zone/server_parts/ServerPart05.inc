                const auto interaction = std::move(continuation).value();
                Log("NPC MENU ACK 0x201D server_ack=1 handle=" +
                    std::to_string(interaction.handle) +
                    " name=" + interaction.sourceName +
                    " role=" + interaction.role +
                    " arg0=" + interaction.roleArgument);

                if (interaction.role == "StoreManager") {
                    const auto storageFrames = Protocol::TW2012::BuildNpcStorageOpenFrames();
                    bool storageOk = true;
                    for (const auto& storageFrame : storageFrames) {
                        auto encoded = Protocol::EncodeFrame(storageFrame);
                        if (!encoded.ok()) {
                            Log("NPC STORAGE frame encode failed: " + encoded.error());
                            storageOk = false;
                            break;
                        }
                        connection->Send(encoded.value());
                    }
                    if (storageOk) {
                        Log("NPC STORAGE opened name=" + interaction.sourceName +
                            " pages=4 retail_order=3,0,1,2");
                    }
                    continue;
                }

                if (interaction.role != "Merchant") {
                    Log("NPC ROLE continuation role=" + interaction.role +
                        " arg0=" + interaction.roleArgument +
                        " execution deferred; client dialog contract completed");
                    continue;
                }
                if (!zoneContent_) {
                    Log("NPC SHOP unavailable for " + interaction.sourceName +
                        ": Zone content catalog is not loaded");
                    continue;
                }

                const auto* commerceNpc = zoneContent_->findCommerce(interaction.sourceName);
                if (!commerceNpc) {
                    Log("NPC SHOP unavailable for " + interaction.sourceName +
                        ": no supported owned NPCItemList is loaded");
                    continue;
                }
                auto shop = BuildNpcMerchantMenuFrame(interaction, *commerceNpc);
                if (!shop.ok()) {
                    Log("NPC SHOP build failed name=" + interaction.sourceName +
                        " roleArg=" + interaction.roleArgument +
                        " error=" + shop.error());
                    continue;
                }
                auto encoded = Protocol::EncodeFrame(shop.value());
                if (!encoded.ok()) {
                    Log("NPC SHOP frame encode failed: " + encoded.error());
                    continue;
                }

                const auto itemCount = commerceNpc->entryCount();
                const auto tableCount = commerceNpc->tables.size();
                const auto unresolved = commerceNpc->unresolved.size();
                std::ostringstream shopTrace;
                shopTrace << "SERVER TX opcode=0x" << std::hex << std::uppercase
                          << static_cast<unsigned>(shop.value().opcode) << ' '
                          << ShopPacketName(interaction.roleArgument)
                          << " handle=" << std::dec << interaction.handle
                          << " name=" << interaction.sourceName
                          << " tables=" << tableCount
                          << " items=" << itemCount
                          << " unresolved=" << unresolved
                          << " payload=" << shop.value().payload.size();
                Log(shopTrace.str());
                connection->Send(encoded.value());
                continue;
            }

            if (frame.opcode == kItemRelocateRequest.wire) {
                if (!inventoryState || activePlayerHandle == 0U) {
                    Log("ITEM RELOCATE 0x300B rejected: no authenticated inventory state");
                    continue;
                }

                auto clientMove = ParseItemRelocateRequest(frame.payload);
                if (!clientMove.ok()) {
                    Log("ITEM RELOCATE 0x300B parse failed: " + clientMove.error());
                    continue;
                }

                const auto lockIndex = nextItemLockIndex;
                ++nextItemLockIndex;
                if (nextItemLockIndex == 0U) nextItemLockIndex = 1U;

                auto prepared = PrepareItemRelocate(
                    *inventoryState,
                    clientMove.value(),
                    lockIndex,
                    1U);
                if (!prepared.ok()) {
                    Log("ITEM RELOCATE 0x300B prepare failed: " + prepared.error());
                    continue;
                }

                const auto* source = inventoryState->Find(prepared.value().sourceLocation);
                if (!source) {
                    Log("ITEM RELOCATE internal error: prepared source disappeared");
                    continue;
                }
                const auto sourceSnapshot = *source;

                Log("CHAR ITEMDB TX 0x3428 player=" +
                    std::to_string(prepared.value().characterRequest.route.playerHandle) +
                    " charReg=" +
                    std::to_string(prepared.value().characterRequest.route.registrationNumber) +
                    " lock=" + std::to_string(lockIndex) +
                    " key=" + std::to_string(sourceSnapshot.itemRegistrationNumber) +
                    " item=" + std::to_string(sourceSnapshot.itemId) +
                    " from=" + std::to_string(prepared.value().sourceLocation) +
                    " to=" + std::to_string(prepared.value().destinationLocation));

                auto persisted = characterService_->Relocate(prepared.value().characterRequest);
                if (!persisted.ok()) {
                    Log("CHAR ITEMDB relocation failed before correlated ACK: " + persisted.error() +
                        "; Zone cache unchanged");
                    continue;
                }
                if (!persisted.value().success) {
                    Log("CHAR ITEMDB RX 0x342A error=" +
                        std::to_string(persisted.value().error) +
                        " lock=" + std::to_string(lockIndex) +
                        "; Zone cache unchanged");
                    continue;
                }

                auto committed = inventoryState->CommitRelocate(
                    prepared.value().sourceLocation,
                    prepared.value().destinationLocation);
                if (!committed.ok()) {
                    Log("ITEM RELOCATE cache commit failed after Character 0x3429: " +
                        committed.error() + "; closing player to force authoritative reload");
                    connection->Close();
                    break;
                }

                auto clientCommit = BuildItemRelocateClientCommitFrames(
                    prepared.value().sourceLocation,
                    prepared.value().destinationLocation,
                    sourceSnapshot.itemId,
                    sourceSnapshot.attributes);
                if (!clientCommit.ok()) {
                    Log("ITEM RELOCATE client commit build failed after persistence: " +
                        clientCommit.error() + "; closing player");
                    connection->Close();
                    break;
                }

                bool commitSendFailed = false;
                for (const auto& commitFrame : clientCommit.value()) {
                    auto encodedCommit = Protocol::EncodeFrame(commitFrame);
                    if (!encodedCommit.ok()) {
                        Log("ITEM RELOCATE client commit encode failed: " +
                            encodedCommit.error());
                        commitSendFailed = true;
                        break;
                    }
                    connection->Send(encodedCommit.value());
                    if (!connection->IsOpen()) {
                        commitSendFailed = true;
                        break;
                    }
                }
                if (commitSendFailed) {
                    Log("ITEM RELOCATE client commit send failed after persistence; closing player");
                    connection->Close();
                    break;
                }

                Log("CHAR ITEMDB RX 0x3429 lock=" + std::to_string(lockIndex) +
                    "; SERVER TX 0x3001/0x3001/0x300C persisted relocation committed");
                continue;
            }

            if (frame.opcode == kMapLoginComplete.wire) {
                if (pendingSameZoneMap) {
                    auto complete = ValidateMapLoginComplete(frame.payload);
                    if (!complete.ok()) {
                        Log("MAP LINKSAME completion 0x1803 rejected: " + complete.error());
                        continue;
                    }
                    activeMap = *pendingSameZoneMap;
                    pendingSameZoneMap.reset();
                    Log("MAP LINKSAME complete map=" + activeMap +
                        "; reusing post-0x1803 world-population boundary");
                }

                if (worldPopulationSent) continue;
                if (!zoneContent_) {
                    Log("WORLD VIS skipped: Zone content catalog unavailable");
                    worldPopulationSent = true;
                    continue;
                }
                if (activeMap.empty() || activePlayerHandle == 0U) {
                    Log("WORLD VIS skipped: no completed MAP_LOGIN state");
                    continue;
                }
                if (!zoneContent_->ownsMap(activeMap)) {
                    Log("WORLD VIS skipped: map=" + activeMap +
                        " is not owned by zone=" + std::to_string(config_.zoneId));
                    worldPopulationSent = true;
                    continue;
