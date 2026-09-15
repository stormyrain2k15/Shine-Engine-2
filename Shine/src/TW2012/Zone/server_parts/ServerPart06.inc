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

            auto request = ParseMapLoginRequest(frame.payload);
            if (!request.ok()) {
                Log("MAP_LOGIN_REQ parse error: " + request.error() +
                    "; no MAP_LOGIN_ACK emitted");
                continue;
            }

            Log("MAP_LOGIN_REQ wldmanhandle=" +
                std::to_string(request.value().worldManagerHandle) +
                " charid=" + request.value().characterIdText +
                " checksum_bytes=" +
                std::to_string(request.value().checksum.size()));

            if (request.value().checksum.empty()) {
                Log("MAP_LOGIN file check SKIP legacy 18-byte request has no SHN checksum block");
            } else {
                const auto checksumRoot = std::filesystem::path(config_.shnDataRoot);
                auto checksum = ValidateShnFileChecksums(checksumRoot, request.value().checksum);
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
            login.worldManagerHandle = request.value().worldManagerHandle;
            login.characterId = request.value().characterId;
            const auto playerHandle = NextPlayerHandle();

