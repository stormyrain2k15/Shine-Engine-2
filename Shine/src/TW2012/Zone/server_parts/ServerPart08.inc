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

            const auto authoritativeTime = ServerTimeState::Instance().Current();
            if (!authoritativeTime.has_value()) {
                Log("SERVER_TIME_NOTIFY missing authoritative WMS 0x0821 snapshot");
                connection->Close();
                break;
            }

            long timeZoneSecondsWest = 0;
            if (_get_timezone(&timeZoneSecondsWest) != 0) {
                Log("SERVER_TIME_NOTIFY _get_timezone failed");
                connection->Close();
                break;
            }
            const auto timeZoneHoursWest =
                static_cast<std::int8_t>(timeZoneSecondsWest / 3600L);
            Protocol::Frame serverTimeFrame{
                kServerTimeNotify.wire,
                EncodeServerTimeNotify(*authoritativeTime, timeZoneHoursWest)};
            auto encodedServerTime = Protocol::EncodeFrame(serverTimeFrame);
            if (!encodedServerTime.ok()) {
                Log("SERVER_TIME_NOTIFY frame encode failed: " + encodedServerTime.error());
                connection->Close();
                break;
            }
            Log(FormatServerTransmitTrace(serverTimeFrame, encodedServerTime.value()));
            connection->Send(encodedServerTime.value());
            if (!connection->IsOpen()) {
                Log("SERVER_TIME_NOTIFY send failed");
                break;
            }
            Log("SERVER TX 0x0849 NC_MISC_SERVER_TIME_NOTIFY_CMD timezone_hours_west=" +
                std::to_string(static_cast<int>(timeZoneHoursWest)) +
                " source=WMS-0x0821");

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
