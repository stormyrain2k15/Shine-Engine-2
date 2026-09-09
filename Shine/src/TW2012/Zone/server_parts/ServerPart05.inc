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