#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/GameLogService/Config.h"
#include "TW2012/GameLogService/S2SSession.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace {
std::filesystem::path WriteConfig(std::string_view text, std::string_view name) {
    auto path = std::filesystem::temp_directory_path() / std::string(name);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
    return path;
}
}

int main() {
    using namespace Shine;
    using namespace Shine::Protocol;
    using namespace Shine::Protocol::TW2012;
    using namespace Shine::TW2012::GameLogService;

    auto configPath = WriteConfig(
        "bind_address = \"127.0.0.1\"\n"
        "port = 9101\n"
        "world_id = 0\n"
        "server_id = 3\n",
        "shine-tw2012-gamelog-good.toml");
    const auto config = LoadConfig(configPath);
    CHECK(config.ok());
    if (config.ok()) {
        CHECK(config.value().bindAddress == "127.0.0.1");
        CHECK(config.value().port == 9101);
        CHECK(config.value().worldId == 0);
        CHECK(config.value().serverId == 3);
    }

    S2SSession wmSession(3);
    const auto wmReady = wmSession.OnAccepted();
    CHECK(wmReady.ok());
    if (wmReady.ok()) {
        CHECK(wmReady.value().opcode == kS2SConnectionReady.wire);
        CHECK(wmReady.value().payload.empty());
        const auto raw = EncodeFrame(wmReady.value());
        CHECK(raw.ok());
        if (raw.ok()) CHECK(raw.value() == ByteVector({0x02, 0x01, 0x08}));
    }

    const S2SConnectionRequest wmRequest{
        .echoData = 0,
        .serverToId = 3,
        .serverFromId = 5,
        .serverFromWorldNum = 0,
        .serverFromZoneNum = 0,
    };
    const auto wmAck = wmSession.OnFrame(Frame{
        kS2SConnectionRequest.wire,
        EncodeS2SConnectionRequest(wmRequest),
    });
    CHECK(wmAck.ok());
    CHECK(wmSession.authenticated());
    if (wmSession.remoteIdentity().has_value()) {
        CHECK(wmSession.remoteIdentity()->serverId == 5);
        CHECK(wmSession.remoteIdentity()->worldId == 0);
        CHECK(wmSession.remoteIdentity()->zoneId == 0);
    }
    if (wmAck.ok() && wmAck.value().has_value()) {
        CHECK(wmAck.value()->opcode == kS2SConnectionAck.wire);
        CHECK(wmAck.value()->payload == ByteVector({0x00, 0x00, 0x00}));
    }

    const auto heartbeat = wmSession.OnFrame(Frame{kS2SHeartbeatRequest.wire, {}});
    CHECK(heartbeat.ok());
    if (heartbeat.ok() && heartbeat.value().has_value()) {
        CHECK(heartbeat.value()->opcode == kS2SHeartbeatAck.wire);
        CHECK(heartbeat.value()->payload.empty());
    }

    // A capture shim must keep the retail peer alive when it emits a GameLog
    // opcode we have not reconstructed yet. Unknown authenticated traffic is
    // intentionally preserved/logged by the server and receives no guessed ACK.
    const auto unknown = wmSession.OnFrame(Frame{0x5A5A, ByteVector{0x01, 0x02, 0x03}});
    CHECK(unknown.ok());
    if (unknown.ok()) CHECK(!unknown.value().has_value());
    CHECK(wmSession.authenticated());

    S2SSession zoneSession(3);
    CHECK(zoneSession.OnAccepted().ok());
    const S2SConnectionRequest zoneRequest{
        .echoData = 0x6D,
        .serverToId = 3,
        .serverFromId = 6,
        .serverFromWorldNum = 0,
        .serverFromZoneNum = 0,
    };
    const auto zoneAck = zoneSession.OnFrame(Frame{
        kS2SConnectionRequest.wire,
        EncodeS2SConnectionRequest(zoneRequest),
    });
    CHECK(zoneAck.ok());
    CHECK(zoneSession.authenticated());
    if (zoneAck.ok() && zoneAck.value().has_value()) {
        CHECK(zoneAck.value()->payload == ByteVector({0x6D, 0x00, 0x00}));
    }

    auto badIdPath = WriteConfig(
        "bind_address = \"127.0.0.1\"\n"
        "port = 9101\n"
        "world_id = 0\n"
        "server_id = 999\n",
        "shine-tw2012-gamelog-bad-id.toml");
    CHECK(!LoadConfig(badIdPath).ok());

    std::filesystem::remove(configPath);
    std::filesystem::remove(badIdPath);
    return FinishTests("TW2012GameLogServiceTests");
}
