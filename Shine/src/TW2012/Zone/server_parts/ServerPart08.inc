            ack.y = base.y;

            auto encodedAck = Protocol::EncodeFrame(
                Protocol::Frame{kMapLoginAck.wire, EncodeMapLoginAck(ack)});
            if (!encodedAck.ok()) {
                Log("MAP_LOGIN_ACK frame encode failed: " + encodedAck.error());
                connection->Close();
                break;
            }

            auto ackFrame = Protocol::DecodeFrame(encodedAck.value());
            if (ackFrame.ok()) Log(FormatServerTransmitTrace(ackFrame.value(), encodedAck.value()));
            connection->Send(encodedAck.value());
            if (!connection->IsOpen()) {
                Log("MAP_LOGIN_ACK send failed");
                break;
            }

            activeMap = loginMap;
            activePlayerHandle = playerHandle;
            activePlayerLevel = base.level;
            pendingSameZoneMap.reset();
            gatePrompt.reset();
            worldPopulationSent = false;
            visibleEntities.clear();
            npcInteraction.Clear();
            Log("SERVER TX 0x1802 NC_MAP_LOGIN_ACK charhandle=" +
                std::to_string(playerHandle) +
                " payload=238 x=" + std::to_string(base.x) +
                " y=" + std::to_string(base.y) +
                "; awaiting client 0x1803 boundary");
        }
    }

    Log("player disconnected");
    connection->Close();
}

void Server::Log(const std::string& message) {
    std::scoped_lock lock(logMutex_);
    std::cerr << "[tw2012-zone] " << message << '\n' << std::flush;
}

}
