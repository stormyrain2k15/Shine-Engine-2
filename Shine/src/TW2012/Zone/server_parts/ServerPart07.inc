            Log("WMS 0x104B NC_CHAR_REGISTNUMBER_REQ player=" +
                std::to_string(playerHandle) +
                " route_reg=4294967295 charid=" + mapLogin.characterIdText +
                " via persistent retail WMS fanout");
            auto transfer =
                worldManagerBootstrap_->BeginCharacterTransfer(playerHandle, login);
            if (!transfer.ok()) {
                Log("WMS character transfer failed: " + transfer.error() +
                    "; MAP_LOGIN_ACK not emitted");
                connection->Close();
                break;
            }

            const auto& registration = transfer.value().registration;
            const auto& base = transfer.value().state.base;
            const auto& shape = transfer.value().state.shape;
            const auto loginMap = FixedText(base.currentMap);
            Log("WMS 0x104C NC_CHAR_REGISTNUMBER_ACK userReg=" +
                std::to_string(registration.userRegistrationNumber) +
                " charReg=" + std::to_string(registration.characterRegistrationNumber));
            Log("WMS 0x101C NC_CHAR_ZONE_CHARDATA_REQ completed player=" +
                std::to_string(playerHandle) +
                " charReg=" + std::to_string(registration.characterRegistrationNumber));
            Log("WMS 0x101F NC_CHAR_ZONE_BASE_CMD charid=" +
                FixedText(base.characterId) +
                " level=" + std::to_string(base.level) +
                " map=" + loginMap +
                " x=" + std::to_string(base.x) +
                " y=" + std::to_string(base.y) +
                " dir=" + std::to_string(base.direction));
            Log("WMS 0x1020 NC_CHAR_ZONE_SHAPE_CMD race=" +
                std::to_string(shape.race) +
                " class=" + std::to_string(shape.classId) +
                " gender=" + std::to_string(shape.gender) +
                " hair=" + std::to_string(shape.hairType) +
                " hairColor=" + std::to_string(shape.hairColor) +
                " face=" + std::to_string(shape.faceShape));
            Log("WMS 0x101D NC_CHAR_ZONE_CHARDATA_ACK wldmanhandle=" +
                std::to_string(transfer.value().worldManagerHandle));

            if (zoneContent_ && !zoneContent_->ownsMap(loginMap)) {
                Log("MAP_LOGIN map=" + loginMap +
                    " is not owned by zone=" + std::to_string(config_.zoneId) +
                    "; cross-zone handoff required; MAP_LOGIN_ACK not emitted");
                connection->Close();
                break;
            }

            auto clientShape = shape;
            if (legacyV2MapLogin) {
                const auto legacyClass =
                    Protocol::V2_2006::TranslateClassIdToLegacy(shape.classId);
                if (!legacyClass.has_value()) {
                    Log("Shine V2 2006 has no legacy class mapping for later class=" +
                        std::to_string(shape.classId));
                    connection->Close();
                    break;
                }
                clientShape.classId = *legacyClass;
                Log("Shine V2 2006 class remap later=" +
                    std::to_string(shape.classId) +
                    " legacy=" + std::to_string(clientShape.classId));
            }

            const auto bootstrapFrames = legacyV2MapLogin
                ? Protocol::V2_2006::BuildPreMapLoginBootstrapFrames()
                : BuildRetailMapLoginBootstrapFrames(base, clientShape);
            bool bootstrapFailed = false;
            for (const auto& bootstrapFrame : bootstrapFrames) {
                auto encodedBootstrap = Protocol::EncodeFrame(bootstrapFrame);
                if (!encodedBootstrap.ok()) {
                    Log("pre-1802 bootstrap frame encode failed: " +
                        encodedBootstrap.error());
                    connection->Close();
                    bootstrapFailed = true;
                    break;
                }

                Log(FormatServerTransmitTrace(bootstrapFrame, encodedBootstrap.value()));
                connection->Send(encodedBootstrap.value());
                if (!connection->IsOpen()) {
                    Log("pre-1802 bootstrap send failed");
                    bootstrapFailed = true;
                    break;
                }
            }
            if (bootstrapFailed) break;
            Log(std::string("SERVER TX ") +
                (legacyV2MapLogin ? "Shine V2 2006" : "retail") +
                " pre-1802 bootstrap frames=" +
                std::to_string(bootstrapFrames.size()) + "; next=0x1802");

            const auto worldDataRoot = ResolveWorldDataRoot(config_);
            auto parameter = BuildMapLoginParameterData(worldDataRoot, base, shape);
            if (!parameter.ok()) {
                Log("MAP_LOGIN_ACK parameter build failed: " + parameter.error());
                connection->Close();
                break;
            }

            MapLoginAck ack;
            ack.characterHandle = playerHandle;
            ack.parameterData = parameter.value();
            ack.x = base.x;