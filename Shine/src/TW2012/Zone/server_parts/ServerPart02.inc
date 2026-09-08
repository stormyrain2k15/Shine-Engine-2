    if (!seedAck.ok()) {
        Log("internal SEED_ACK decode failed: " + seedAck.error());
        connection->Close();
        Log("player disconnected");
        return;
    }

    Log(FormatServerTransmitTrace(seedAck.value(), started.value()));
    connection->Send(started.value());
    if (!connection->IsOpen()) {
        Log("SEED_ACK send failed");
        Log("player disconnected");
        return;
    }
    Log("SEED_ACK sent xor_position=" + std::to_string(xorPosition) +
        "; awaiting encrypted request");

    std::array<Byte, 4096> buffer{};
    while (connection->IsOpen()) {
        auto received = connection->Receive(buffer);
        if (!received.ok()) {
            Log("player receive failed: " + received.error());
            break;
        }
        if (received.value() == 0) break;

        const ByteView raw(buffer.data(), received.value());
        Log(FormatClientRawTrace(raw));

        auto update = session.Push(raw);
        if (!update.ok()) {
            Log("player protocol receive error: " + update.error());
            connection->Close();
            break;
        }

        for (const auto& frame : update.value().frames) {
            Log(FormatClientRequestTrace(frame));
            Log(FormatClientPayloadTrace(frame, false));

            std::ostringstream opcodeText;
            opcodeText << "player opcode=0x" << std::hex << std::uppercase
                       << static_cast<unsigned>(frame.opcode)
                       << " payload=" << std::dec << frame.payload.size();
            Log(opcodeText.str());

            if (frame.opcode == kBattleTargetRequest.wire) {
                auto handle = ParseWorldObjectHandle(frame.payload);
                if (!handle.ok()) {
                    Log("WORLD TARGET invalid 0x2401 payload: " + handle.error());
                    continue;
                }

                const auto* entity = FindVisibleWorldEntity(visibleEntities, handle.value());
                if (!entity) {
                    Log("WORLD TARGET handle=" + std::to_string(handle.value()) +
                        " not found in current visible entity set");
                    continue;
                }

                auto target = BuildTargetInfoFrame(*entity);
                if (!target.ok()) {
                    Log("WORLD TARGET build failed: " + target.error());
                    continue;
                }
                auto encoded = Protocol::EncodeFrame(target.value());
                if (!encoded.ok()) {
                    Log("WORLD TARGET frame encode failed: " + encoded.error());
                    continue;
                }

                Log("SERVER TX opcode=0x2402 NC_BAT_TARGETINFO_CMD handle=" +
                    std::to_string(entity->handle) +
                    " name=" + entity->spawn.sourceName +
                    " hp=" + std::to_string(entity->spawn.maxHp) +
                    " sp=" + std::to_string(entity->spawn.maxSp) +
                    " payload=22");
                connection->Send(encoded.value());
                continue;
            }

            if (frame.opcode == kNpcClick.wire) {
                auto handle = ParseWorldObjectHandle(frame.payload);
                if (!handle.ok()) {
                    Log("NPC INTERACT invalid 0x200A payload: " + handle.error());
                    continue;
                }

                const auto* entity = FindVisibleWorldEntity(visibleEntities, handle.value());
                if (!entity) {
                    Log("NPC INTERACT handle=" + std::to_string(handle.value()) +
                        " not found in current visible entity set");
                    continue;
                }
                if (entity->spawn.kind != Data::WorldVisualSpawnKind::Npc) {
                    Log("NPC INTERACT handle=" + std::to_string(handle.value()) +
                        " name=" + entity->spawn.sourceName + " ignored: entity is not ShineNPC");
                    continue;
                }

                Log("NPC INTERACT handle=" + std::to_string(entity->handle) +
                    " name=" + entity->spawn.sourceName +
