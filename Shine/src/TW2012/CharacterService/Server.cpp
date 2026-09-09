#include "TW2012/CharacterService/Server.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/ItemDbPackets.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "Protocol/TW2012/S2SCaptureTrace.h"
#include "TW2012/CharacterService/ItemDbHandler.h"
#include "TW2012/CharacterService/S2SSession.h"

#include <algorithm>
#include <array>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <thread>

namespace Shine::TW2012::CharacterService {
namespace {

std::string Hex(ByteView bytes) {
    std::ostringstream out;
    out << std::hex << std::uppercase << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i != 0) out << '-';
        out << std::setw(2) << static_cast<unsigned>(bytes[i]);
    }
    return out.str();
}

}

Server::Server(Config config, ICharacterRepository& characters)
    : config_(std::move(config)),
      characters_(characters),
      avatarList_(characters),
      avatarCreate_(characters),
      server_(config_.bindAddress, config_.port) {}

void Server::Run() {
    Log("accepting S2S connections on " + config_.bindAddress + ':' + std::to_string(config_.port));

    for (;;) {
        auto accepted = server_.Accept();
        if (!accepted.ok()) {
            Log("S2S accept failed: " + accepted.error());
            continue;
        }

        const auto connectionId = nextConnectionId_.fetch_add(1);
        Log("CHAR-S2S conn=" + std::to_string(connectionId) + " accepted");
        std::thread([this, connectionId, connection = std::move(accepted).value()]() mutable {
            ServeConnection(connectionId, std::move(connection));
        }).detach();
    }
}

void Server::ServeConnection(
    std::uint64_t connectionId,
    std::unique_ptr<Net::TcpConnection> connection) {
    using namespace Protocol::TW2012;

    const auto log = [this, connectionId](const std::string& message) {
        Log("CHAR-S2S conn=" + std::to_string(connectionId) + ' ' + message);
    };

    const auto sendFrame = [&](const Protocol::Frame& frame, std::string_view name) {
        auto encoded = Protocol::EncodeFrame(frame);
        if (!encoded.ok()) {
            log(std::string(name) + " encode failed: " + encoded.error());
            return false;
        }
        connection->Send(encoded.value());
        if (!connection->IsOpen()) return false;
        log(std::string(name) + " sent payload=" + std::to_string(frame.payload.size()));
        return true;
    };

    S2SSession session(config_.serverId);
    ItemDbHandler itemDb(characters_);

    auto ready = session.OnAccepted();
    if (!ready.ok()) {
        log("S2S ready state failed: " + ready.error());
        connection->Close();
        return;
    }
    auto encodedReady = Protocol::EncodeFrame(ready.value());
    if (!encodedReady.ok()) {
        log("S2S RDY encode failed: " + encodedReady.error());
        connection->Close();
        return;
    }
    connection->Send(encodedReady.value());
    log("S2S RDY sent");

    ByteVector pending;
    std::array<Byte, 4096> receiveBuffer{};

    while (connection->IsOpen()) {
        auto received = connection->Receive(receiveBuffer);
        if (!received.ok()) {
            log("S2S receive failed: " + received.error());
            break;
        }
        if (received.value() == 0) break;

        Log(FormatS2SRawChunkTrace(
            "CHAR-S2S",
            connectionId,
            ByteView(receiveBuffer.data(), received.value())));

        pending.insert(
            pending.end(),
            receiveBuffer.begin(),
            receiveBuffer.begin() + static_cast<std::ptrdiff_t>(received.value()));

        for (;;) {
            const auto probe = Protocol::ProbeFrame(pending);
            if (probe.status == Protocol::FrameProbeStatus::NeedMore) break;
            if (probe.status == Protocol::FrameProbeStatus::Invalid) {
                log("S2S frame rejected: " + probe.error);
                connection->Close();
                return;
            }

            ByteVector rawFrame(
                pending.begin(),
                pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
            pending.erase(
                pending.begin(),
                pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));

            auto frame = Protocol::DecodeFrame(rawFrame);
            if (!frame.ok()) {
                log("S2S frame decode failed: " + frame.error());
                connection->Close();
                return;
            }

            Log(FormatS2SFrameTrace("CHAR-S2S", connectionId, frame.value(), rawFrame));

            if (session.authenticated() && frame.value().opcode == kUserAvatarListRequest.wire) {
                auto request = DecodeAvatarListRequest(frame.value().payload);
                if (!request.ok()) {
                    log("AVATAR_LIST_REQ rejected: " + request.error());
                    connection->Close();
                    return;
                }

                log("AVATAR_LIST_REQ session=" +
                    std::to_string(request.value().sessionHandle) +
                    " account=" + std::to_string(request.value().accountId));

                auto response = avatarList_.Handle(frame.value());
                if (!response.ok()) {
                    log("AVATAR_LIST_REQ handler failed: " + response.error());
                    connection->Close();
                    return;
                }

                auto info = ValidateAvatarInfoResponse(response.value().payload);
                if (!info.ok()) {
                    log("AVATARINFO_ACK validation failed: " + info.error());
                    connection->Close();
                    return;
                }

                auto encoded = Protocol::EncodeFrame(response.value());
                if (!encoded.ok()) {
                    log("AVATARINFO_ACK encode failed: " + encoded.error());
                    connection->Close();
                    return;
                }
                connection->Send(encoded.value());
                if (!connection->IsOpen()) return;

                if (info.value().backendFailure) {
                    log("AVATARINFO_ACK session=" +
                        std::to_string(info.value().sessionHandle) + " backend_failure");
                } else {
                    log("AVATARINFO_ACK session=" +
                        std::to_string(info.value().sessionHandle) +
                        " avatars=" + std::to_string(info.value().avatarCount));
                }
                continue;
            }

            if (session.authenticated() && frame.value().opcode == kAvatarCreateDataRequest.wire) {
                auto request = DecodeAvatarCreateDataRequest(frame.value().payload);
                if (!request.ok()) {
                    log("AVATAR_CREATE_DATA_REQ rejected: " + request.error());
                    connection->Close();
                    return;
                }

                log("AVATAR_CREATE_DATA_REQ session=" +
                    std::to_string(request.value().sessionHandle) +
                    " account=" + std::to_string(request.value().accountId) +
                    " slot=" + std::to_string(request.value().clientData.slot) +
                    " name=" + request.value().clientData.name);

                auto response = avatarCreate_.Handle(frame.value());
                if (!response.ok()) {
                    log("AVATAR_CREATE_DATA_REQ handler failed: " + response.error());
                    connection->Close();
                    return;
                }

                if (response.value().opcode == kAvatarCreateDataFailAck.wire) {
                    auto failure = DecodeAvatarCreateDataFailure(response.value().payload);
                    if (!failure.ok()) {
                        log("AVATAR_CREATE_DATA_FAIL_ACK validation failed: " + failure.error());
                        connection->Close();
                        return;
                    }
                    log("AVATAR_CREATE_DATA_FAIL_ACK session=" +
                        std::to_string(failure.value().sessionHandle) +
                        " name=" + failure.value().name +
                        " error=" + std::to_string(failure.value().error));
                } else if (response.value().opcode == kAvatarCreateDataSuccessAck.wire) {
                    auto success = ValidateAvatarCreateDataSuccess(response.value().payload);
                    if (!success.ok()) {
                        log("AVATAR_CREATE_DATA_SUC_ACK validation failed: " + success.error());
                        connection->Close();
                        return;
                    }
                    log("AVATAR_CREATE_DATA_SUC_ACK session=" +
                        std::to_string(success.value().sessionHandle) +
                        " name=" + request.value().clientData.name);
                } else {
                    log("AVATAR_CREATE_DATA_REQ handler returned unexpected opcode");
                    connection->Close();
                    return;
                }

                auto encoded = Protocol::EncodeFrame(response.value());
                if (!encoded.ok()) {
                    log("AVATAR_CREATE_DATA response encode failed: " + encoded.error());
                    connection->Close();
                    return;
                }
                connection->Send(encoded.value());
                if (!connection->IsOpen()) return;
                continue;
            }

            const auto remote = session.remoteIdentity();

            if (session.authenticated() && remote.has_value() && remote->serverId == 5 &&
                frame.value().opcode == kGuildDbAllRequest.wire) {
                auto opaque = DecodeGuildDbAllRequest(frame.value().payload);
                if (!opaque.ok()) {
                    log("NC_GUILD_DB_ALL_REQ 0x7456 rejected: " + opaque.error());
                    connection->Close();
                    return;
                }

                log("NC_GUILD_DB_ALL_REQ 0x7456 opaque=" +
                    std::to_string(opaque.value()) +
                    "; sending empty-success preload");
                if (!sendFrame(Protocol::Frame{
                        kGuildDbAllAck.wire,
                        EncodeGuildDbAllEmptySuccess()},
                        "NC_GUILD_DB_ALL_ACK 0x7457")) {
                    connection->Close();
                    return;
                }
                continue;
            }

            if (session.authenticated() && remote.has_value() && remote->serverId == 5 &&
                frame.value().opcode == kGuildDbTokenAllRequest.wire) {
                auto opaque = DecodeGuildDbTokenAllRequest(frame.value().payload);
                if (!opaque.ok()) {
                    log("NC_GUILD_DB_TOKEN_ALL_REQ 0x74BC rejected: " + opaque.error());
                    connection->Close();
                    return;
                }

                log("NC_GUILD_DB_TOKEN_ALL_REQ 0x74BC opaque=" +
                    std::to_string(opaque.value()) +
                    "; sending empty-success preload");
                if (!sendFrame(Protocol::Frame{
                        kGuildDbTokenAllAck.wire,
                        EncodeGuildDbTokenAllEmptySuccess()},
                        "NC_GUILD_DB_TOKEN_ALL_ACK 0x74BD")) {
                    connection->Close();
                    return;
                }
                continue;
            }

            if (session.authenticated() && remote.has_value() && remote->serverId == 5 &&
                frame.value().opcode == kGuildTournamentDbGetRequest.wire) {
                auto gtNo = DecodeGuildTournamentDbGetRequest(frame.value().payload);
                if (!gtNo.ok()) {
                    log("NC_GUILD_TOURNAMENT_DB_GET_REQ 0x7485 rejected: " + gtNo.error());
                    connection->Close();
                    return;
                }

                log("NC_GUILD_TOURNAMENT_DB_GET_REQ 0x7485 gtNo=" +
                    std::to_string(gtNo.value()) +
                    "; sending oracle-proven empty-success bootstrap");
                if (!sendFrame(Protocol::Frame{
                        kGuildTournamentDbGetAck.wire,
                        EncodeGuildTournamentDbGetEmptySuccess()},
                        "NC_GUILD_TOURNAMENT_DB_GET_ACK 0x7486")) {
                    connection->Close();
                    return;
                }
                continue;
            }

            if (session.authenticated() && remote.has_value() && remote->serverId == 5 &&
                frame.value().opcode == kCharacterDataRequest.wire) {
                auto request = DecodeCharacterDataRequest(frame.value().payload);
                if (!request.ok()) {
                    log("NC_CHAR_CHARDATA_REQ rejected: " + request.error());
                    connection->Close();
                    return;
                }

                log("NC_CHAR_CHARDATA_REQ session=" +
                    std::to_string(request.value().sessionHandle) +
                    " charNo=" + std::to_string(request.value().charNo));

                auto state = characters_.LoadState(request.value().charNo);
                if (!state.ok()) {
                    log("NC_CHAR_CHARDATA_REQ DB load failed charNo=" +
                        std::to_string(request.value().charNo) + ": " + state.error() +
                        "; 0x1006 body semantics not guessed");
                    connection->Close();
                    return;
                }

                if (!sendFrame(Protocol::Frame{
                        kCharacterDataBaseCommand.wire,
                        EncodeCharacterDataBaseResponse(request.value().sessionHandle, state.value().base)},
                        "NC_CHAR_BASE_CMD 0x1007")) {
                    connection->Close();
                    return;
                }
                if (!sendFrame(Protocol::Frame{
                        kCharacterDataShapeCommand.wire,
                        EncodeCharacterDataShapeResponse(request.value().sessionHandle, state.value().shape)},
                        "NC_CHAR_SHAPE_CMD 0x1008")) {
                    connection->Close();
                    return;
                }
                if (!sendFrame(Protocol::Frame{
                        kCharacterDataAck.wire,
                        EncodeCharacterDataAck(request.value().sessionHandle)},
                        "NC_CHAR_CHARDATA_ACK 0x1005")) {
                    connection->Close();
                    return;
                }

                log("NC_CHAR_CHARDATA transaction complete session=" +
                    std::to_string(request.value().sessionHandle) +
                    " charNo=" + std::to_string(request.value().charNo));
                continue;
            }

            if (session.authenticated() && remote.has_value() && remote->serverId == 6 &&
                frame.value().opcode == kItemDbRelocateRequest.wire) {
                auto response = itemDb.Handle(frame.value());
                if (!response.ok()) {
                    log("NC_ITEMDB_RELOC_REQ 0x3428 rejected: " + response.error());
                    connection->Close();
                    return;
                }
                const auto success = response.value().opcode == kItemDbRelocateSuccessAck.wire;
                if (!sendFrame(
                        response.value(),
                        success ? "NC_ITEMDB_RELOCSUC_ACK 0x3429"
                                : "NC_ITEMDB_RELOCFAIL_ACK 0x342A")) {
                    connection->Close();
                    return;
                }
                log(std::string("NC_ITEMDB_RELOC_REQ durable result=") +
                    (success ? "success" : "failure"));
                continue;
            }

            if (session.authenticated() && remote.has_value() && remote->serverId == 6 &&
                frame.value().opcode != kS2SHeartbeatRequest.wire &&
                frame.value().opcode != kS2SHeartbeatAck.wire) {
                std::ostringstream opcode;
                opcode << std::hex << std::uppercase << std::setw(4) << std::setfill('0')
                       << static_cast<unsigned>(frame.value().opcode);
                log("ZONE RX server=6 opcode=0x" + opcode.str() +
                    " payload=" + std::to_string(frame.value().payload.size()) +
                    " raw=" + Hex(rawFrame));
                log("ZONE RX plaintext=" +
                    (frame.value().payload.empty() ? std::string("<empty>") : Hex(frame.value().payload)) +
                    "; unsupported ITEMDB/gameplay opcode remains capture-only");
                continue;
            }

            const bool wasAuthenticated = session.authenticated();
            auto response = session.OnFrame(frame.value());
            if (!response.ok()) {
                log("S2S protocol rejected: " + response.error());
                connection->Close();
                return;
            }

            if (!wasAuthenticated && session.authenticated()) {
                const auto& identity = session.remoteIdentity();
                if (identity.has_value()) {
                    log("S2S REQ from server=" + std::to_string(identity->serverId) +
                        " world=" + std::to_string(identity->worldId) +
                        " zone=" + std::to_string(identity->zoneId));
                }
            }

            if (!response.value().has_value()) {
                if (frame.value().opcode == kS2SHeartbeatAck.wire) {
                    log("S2S HEARTBEAT_ACK received");
                }
                continue;
            }

            auto encoded = Protocol::EncodeFrame(*response.value());
            if (!encoded.ok()) {
                log("S2S response encode failed: " + encoded.error());
                connection->Close();
                return;
            }
            connection->Send(encoded.value());
            if (!connection->IsOpen()) return;

            if (response.value()->opcode == kS2SConnectionAck.wire) {
                log("S2S ACK sent; session authenticated");
            } else if (response.value()->opcode == kS2SHeartbeatAck.wire) {
                log("S2S HEARTBEAT_ACK sent");
            }
        }
    }

    log("S2S peer disconnected");
}

void Server::Log(const std::string& message) {
    std::lock_guard<std::mutex> lock(logMutex_);
    std::cerr << "[tw2012-char] " << message << '\n' << std::flush;
}

}
