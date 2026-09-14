                }

                const auto spawns = zoneContent_->spawnsForMap(activeMap);
                Log("WORLD VIS map=" + activeMap +
                    " entities=" + std::to_string(spawns.size()) +
                    " boundary=post-0x1803");
                auto visibility = BuildInitialWorldVisibilityFrames(
                    spawns, activePlayerHandle, 32U);
                if (!visibility.ok()) {
                    Log("WORLD VIS build failed: " + visibility.error());
                    continue;
                }

                bool sendFailed = false;
                std::size_t batchIndex = 0;
                for (const auto& worldFrame : visibility.value().frames) {
                    auto encoded = Protocol::EncodeFrame(worldFrame);
                    if (!encoded.ok()) {
                        Log("WORLD VIS frame encode failed: " + encoded.error());
                        sendFailed = true;
                        break;
                    }
                    const auto batchCount = worldFrame.payload.empty()
                        ? 0U
                        : static_cast<unsigned>(worldFrame.payload.front());
                    Log("SERVER TX opcode=0x1C09 NC_BRIEFINFO_MOB_CMD map=" + activeMap +
                        " batch=" + std::to_string(++batchIndex) +
                        " mobs=" + std::to_string(batchCount) +
                        " payload=" + std::to_string(worldFrame.payload.size()));
                    connection->Send(encoded.value());
                    if (!connection->IsOpen()) {
                        Log("WORLD VIS send failed");
                        sendFailed = true;
                        break;
                    }
                }
                if (!sendFailed) {
                    visibleEntities = visibility.value().entities;
                    worldPopulationSent = true;
                    Log("WORLD VIS complete map=" + activeMap +
                        " entities=" + std::to_string(visibility.value().entityCount) +
                        " batches=" + std::to_string(visibility.value().frames.size()) +
                        " interactive_handles=" + std::to_string(visibleEntities.size()));
                }
                continue;
            }

            if (frame.opcode != kMapLoginRequest.wire) continue;

            Protocol::TW2012::MapLoginRequest mapLogin;
            bool legacyV2MapLogin = false;

            if (frame.payload.size() == Protocol::V2_2006::kMapLoginRequestPayloadSize) {
                auto legacyRequest = Protocol::V2_2006::ParseMapLoginRequest(frame.payload);
                if (!legacyRequest.ok()) {
                    Log("Shine V2 MAP_LOGIN_REQ parse error: " + legacyRequest.error() +
                        "; no MAP_LOGIN_ACK emitted");
                    continue;
                }
                mapLogin.worldManagerHandle = legacyRequest.value().worldManagerHandle;
                mapLogin.characterId = legacyRequest.value().characterId;
                mapLogin.characterIdText = legacyRequest.value().characterIdText;
                legacyV2MapLogin = true;
            } else {
                auto request = ParseMapLoginRequest(frame.payload);
                if (!request.ok()) {
                    Log("MAP_LOGIN_REQ parse error: " + request.error() +
                        "; no MAP_LOGIN_ACK emitted");
                    continue;
                }
                mapLogin = request.value();
            }

            Log("MAP_LOGIN_REQ wldmanhandle=" +
                std::to_string(mapLogin.worldManagerHandle) +
                " charid=" + mapLogin.characterIdText +
                " checksum_bytes=" +
                std::to_string(mapLogin.checksum.size()));

            if (legacyV2MapLogin) {
                Log("MAP_LOGIN file check skipped for Shine V2 2006; client has no SHN checksum block");
            } else {
                const auto checksumRoot = std::filesystem::path(config_.shnDataRoot);
                auto checksum = ValidateShnFileChecksums(checksumRoot, mapLogin.checksum);
                if (!checksum.ok()) {
                    Log("MAP_LOGIN file check ERROR: " + checksum.error() +
                        "; fail-closed; MAP_LOGIN_ACK not emitted");
                    connection->Close();
                    break;
                }
                if (checksum.value().mismatch) {
                    const auto& mismatch = *checksum.value().mismatch;
                    Log("MAP_LOGIN file check MISMATCH index=" +
                        std::to_string(mismatch.index) +
                        " file=" + mismatch.fileName +
                        " client=" + mismatch.expectedClientHash +
                        " server=" + mismatch.serverHash +
                        "; fail-closed; MAP_LOGIN_ACK not emitted");
                    connection->Close();
                    break;
                }
                Log("MAP_LOGIN file check PASS files=" + std::to_string(kCheckedShnFileCount));
            }

            ZoneCharacterLoginKey login;
            login.worldManagerHandle = mapLogin.worldManagerHandle;
            login.characterId = mapLogin.characterId;
            const auto playerHandle = NextPlayerHandle();
