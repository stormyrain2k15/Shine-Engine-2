                    // Retail CN2012 0x201C carries the MobInfo/NpcDialogData ID,
                    // not the transient world-object handle used by 0x200A/0x2401.
                    const auto menu = BuildNpcMenuOpenFrame(entity->spawn.mobId);
                    auto encoded = Protocol::EncodeFrame(menu);
                    if (!encoded.ok()) {
                        npcInteraction.Clear();
                        Log("NPC MENUOPEN frame encode failed: " + encoded.error());
                        continue;
                    }
                    Log("SERVER TX opcode=0x201C NC_ACT_NPCMENUOPEN dialogId=" +
                        std::to_string(entity->spawn.mobId) +
                        " handle=" + std::to_string(entity->handle) + " payload=2");
                    connection->Send(encoded.value());
                } else {
                    npcInteraction.Clear();
                    Log("NPC ROLE direct role=" + entity->spawn.npcRole +
                        " arg0=" + entity->spawn.npcRoleArg0 +
                        " execution deferred; source semantics retained");
                }
                continue;
            }

            if (frame.opcode == kNpcEndOfTrade.wire) {
                npcInteraction.Clear();
                gatePrompt.reset();
                Log("NPC ENDOFTRADE 0x200B; interaction state cleared");
                continue;
            }

            if (frame.opcode == kMenuServerMenuAck.wire) {
                if (!gatePrompt) {
                    Log("GATE SERVERMENU_ACK 0x3C02 rejected: no pending Gate confirmation");
                    continue;
                }
                auto resolved = ResolveGateServerMenuAck(*gatePrompt, frame.payload);
                if (!resolved.ok()) {
                    Log("GATE SERVERMENU_ACK 0x3C02 rejected: " + resolved.error());
                    gatePrompt.reset();
                    continue;
                }
                auto destination = std::move(resolved).value();
                gatePrompt.reset();
                if (!destination) {
                    Log("GATE SERVERMENU_ACK 0x3C02 reply=1; travel cancelled");
                    continue;
                }
                Log("GATE SERVERMENU_ACK 0x3C02 reply=0; destination=" +
                    destination->link.mapClient);
                beginSameZoneGateLink(*destination);
                continue;
            }

            if (frame.opcode == kMapMultiLink.wire) {
                if (!gatePrompt) {
                    Log("GATE MULTY_LINK_SELECT_REQ 0x181F rejected: no pending Gate selection");
                    continue;
                }
                auto resolved = ResolveGateMultiLinkSelection(*gatePrompt, frame.payload);
                if (!resolved.ok()) {
                    Log("GATE MULTY_LINK_SELECT_REQ 0x181F rejected: " + resolved.error());
                    gatePrompt.reset();
                    continue;
                }

                auto result = std::move(resolved).value();
                auto encodedAck = Protocol::EncodeFrame(result.ack);
                if (!encodedAck.ok()) {
                    Log("GATE MULTY_LINK_SELECT_ACK 0x1820 encode failed: " + encodedAck.error());
                    gatePrompt.reset();
                    continue;
                }
                connection->Send(encodedAck.value());
                if (!connection->IsOpen()) {
                    Log("GATE MULTY_LINK_SELECT_ACK 0x1820 send failed");
                    gatePrompt.reset();
                    continue;
                }

                auto destination = std::move(result.destination);
                gatePrompt.reset();
                if (!destination) {
                    Log("SERVER TX 0x1820 NC_MAP_MULTY_LINK_SELECT_ACK rejected unknown destination");
                    continue;
                }
                Log("SERVER TX 0x1820 NC_MAP_MULTY_LINK_SELECT_ACK success destination=" +
                    destination->link.mapClient);
                beginSameZoneGateLink(*destination);
                continue;
            }

            if (frame.opcode == kNpcMenuOpenAck.wire) {
                auto continuation = npcInteraction.ConsumeMenuAck(frame.payload);
                if (!continuation.ok()) {
                    Log("NPC MENU ACK 0x201D rejected: " + continuation.error());
                    continue;
                }

