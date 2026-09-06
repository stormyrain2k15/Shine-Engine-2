#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/CharacterService/AvatarListHandler.h"
#include "TW2012/CharacterService/Config.h"
#include "TW2012/CharacterService/S2SSession.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {
std::filesystem::path WriteConfig(std::string_view text, std::string_view name) {
    auto path = std::filesystem::temp_directory_path() / std::string(name);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
    return path;
}

class FakeCharacterRepository final
    : public Shine::TW2012::CharacterService::ICharacterRepository {
public:
    Shine::Result<std::vector<Shine::Protocol::TW2012::AvatarInformation>> List(
        std::uint32_t accountId) override {
        lastAccountId = accountId;
        if (fail) {
            return Shine::Result<std::vector<Shine::Protocol::TW2012::AvatarInformation>>::Failure(
                "synthetic roster failure");
        }
        return Shine::Result<std::vector<Shine::Protocol::TW2012::AvatarInformation>>::Success(avatars);
    }

    std::int32_t Create(
        std::uint32_t,
        std::uint8_t,
        std::uint8_t,
        const Shine::Protocol::TW2012::AvatarCreateRequest&) override {
        return 0;
    }

    Shine::Result<Shine::Protocol::TW2012::CharacterStateData> LoadState(
        std::int32_t) override {
        return Shine::Result<Shine::Protocol::TW2012::CharacterStateData>::Failure(
            "unused fake character state");
    }

    std::uint32_t lastAccountId{};
    bool fail{};
    std::vector<Shine::Protocol::TW2012::AvatarInformation> avatars;
};
}

int main() {
    using namespace Shine;
    using namespace Shine::Protocol;
    using namespace Shine::Protocol::TW2012;
    using namespace Shine::TW2012::CharacterService;

    auto configPath = WriteConfig(
        "bind_address = \"127.0.0.1\"\n"
        "port = 9100\n"
        "world_id = 0\n"
        "server_id = 2\n",
        "shine-tw2012-character-good.toml");
    const auto config = LoadConfig(configPath);
    CHECK(config.ok());
    if (config.ok()) {
        CHECK(config.value().bindAddress == "127.0.0.1");
        CHECK(config.value().port == 9100);
        CHECK(config.value().worldId == 0);
        CHECK(config.value().serverId == 2);
    }

    auto badServerIdPath = WriteConfig(
        "bind_address = \"127.0.0.1\"\n"
        "port = 9100\n"
        "world_id = 0\n"
        "server_id = 999\n",
        "shine-tw2012-character-bad-id.toml");
    CHECK(!LoadConfig(badServerIdPath).ok());

    S2SSession session(2);
    CHECK(!session.authenticated());

    const auto ready = session.OnAccepted();
    CHECK(ready.ok());
    if (ready.ok()) {
        CHECK(ready.value().opcode == kS2SConnectionReady.wire);
        CHECK(ready.value().payload.empty());
        const auto raw = EncodeFrame(ready.value());
        CHECK(raw.ok());
        if (raw.ok()) CHECK(raw.value() == ByteVector({0x02, 0x01, 0x08}));
    }

    const S2SConnectionRequest wmRequest{
        .echoData = 0,
        .serverToId = 2,
        .serverFromId = 5,
        .serverFromWorldNum = 0,
        .serverFromZoneNum = 0,
    };
    const Frame requestFrame{kS2SConnectionRequest.wire, EncodeS2SConnectionRequest(wmRequest)};
    const auto ack = session.OnFrame(requestFrame);
    CHECK(ack.ok());
    CHECK(session.authenticated());
    if (session.remoteIdentity().has_value()) {
        CHECK(session.remoteIdentity()->serverId == 5);
        CHECK(session.remoteIdentity()->worldId == 0);
        CHECK(session.remoteIdentity()->zoneId == 0);
    }
    if (ack.ok()) {
        CHECK(ack.value().has_value());
        if (ack.value().has_value()) {
            CHECK(ack.value()->opcode == kS2SConnectionAck.wire);
            CHECK(ack.value()->payload == ByteVector({0x00, 0x00, 0x00}));
            const auto raw = EncodeFrame(*ack.value());
            CHECK(raw.ok());
            if (raw.ok()) CHECK(raw.value() == ByteVector({0x05, 0x03, 0x08, 0x00, 0x00, 0x00}));
        }
    }

    const auto enterList = session.OnFrame(Frame{
        kGuildTournamentEnterListDbGetRequest.wire,
        ByteVector{0x00, 0x00, 0x00, 0x00}});
    CHECK(enterList.ok());
    if (enterList.ok()) {
        CHECK(enterList.value().has_value());
        if (enterList.value().has_value()) {
            CHECK(enterList.value()->opcode == kGuildTournamentEnterListDbGetAck.wire);
            CHECK(enterList.value()->payload == ByteVector({0x50, 0x0D, 0x03, 0x00, 0x00}));
        }
    }

    const auto academy = session.OnFrame(Frame{
        kGuildAcademyStartDbAllRequest.wire,
        ByteVector{0x30}});
    CHECK(academy.ok());
    if (academy.ok()) {
        CHECK(academy.value().has_value());
        if (academy.value().has_value()) {
            CHECK(academy.value()->opcode == kGuildAcademyStartDbAllAck.wire);
            CHECK(academy.value()->payload == ByteVector({0x80, 0x17, 0x03, 0x00, 0x00}));
        }
    }

    const auto heartbeatRequest = session.OnFrame(Frame{kS2SHeartbeatRequest.wire, {}});
    CHECK(heartbeatRequest.ok());
    if (heartbeatRequest.ok()) {
        CHECK(heartbeatRequest.value().has_value());
        if (heartbeatRequest.value().has_value()) {
            CHECK(heartbeatRequest.value()->opcode == kS2SHeartbeatAck.wire);
            CHECK(heartbeatRequest.value()->payload.empty());
            const auto raw = EncodeFrame(*heartbeatRequest.value());
            CHECK(raw.ok());
            if (raw.ok()) CHECK(raw.value() == ByteVector({0x02, 0x05, 0x08}));
        }
    }

    const auto heartbeatAck = session.OnFrame(Frame{kS2SHeartbeatAck.wire, {}});
    CHECK(heartbeatAck.ok());
    if (heartbeatAck.ok()) CHECK(!heartbeatAck.value().has_value());

    CHECK(!session.OnFrame(Frame{kS2SHeartbeatRequest.wire, ByteVector{0x00}}).ok());
    CHECK(!session.OnFrame(Frame{0x0806, {}}).ok());
    CHECK(!session.OnFrame(requestFrame).ok());

    S2SSession beforeReady(2);
    CHECK(!beforeReady.OnFrame(requestFrame).ok());
    CHECK(!beforeReady.authenticated());

    S2SSession wrongOpcode(2);
    CHECK(wrongOpcode.OnAccepted().ok());
    CHECK(!wrongOpcode.OnFrame(Frame{kS2SConnectionAck.wire, ByteVector{0, 0, 0}}).ok());
    CHECK(!wrongOpcode.authenticated());

    S2SSession wrongTarget(2);
    CHECK(wrongTarget.OnAccepted().ok());
    auto wrongPayload = EncodeS2SConnectionRequest(wmRequest);
    wrongPayload[1] = 3;
    wrongPayload[5] = 8;
    CHECK(!wrongTarget.OnFrame(Frame{kS2SConnectionRequest.wire, wrongPayload}).ok());
    CHECK(!wrongTarget.authenticated());

    FakeCharacterRepository repository;
    AvatarListHandler avatarList(repository);
    const Frame avatarRequest{
        kUserAvatarListRequest.wire,
        EncodeAvatarListRequest(AvatarListRequest{.sessionHandle = 0x1234, .accountId = 6}),
    };

    const auto emptyRoster = avatarList.Handle(avatarRequest);
    CHECK(emptyRoster.ok());
    CHECK(repository.lastAccountId == 6);
    if (emptyRoster.ok()) {
        CHECK(emptyRoster.value().opcode == kUserAvatarInfoAck.wire);
        CHECK(emptyRoster.value().payload == ByteVector({0x34, 0x12, 0x00}));
    }

    Protocol::TW2012::AvatarInformation stormy;
    stormy.charNo = 77;
    stormy.name = "Stormy";
    stormy.level = 1;
    stormy.slot = 0;
    stormy.map = "Rou";
    stormy.loginZone = "Rou";
    stormy.race = 1;
    stormy.classId = 16;
    stormy.gender = 0;
    stormy.hair = 0;
    stormy.hairColor = 0;
    stormy.face = 1;
    repository.avatars = {stormy};

    const auto oneRoster = avatarList.Handle(avatarRequest);
    CHECK(oneRoster.ok());
    if (oneRoster.ok()) {
        CHECK(oneRoster.value().opcode == kUserAvatarInfoAck.wire);
        CHECK(oneRoster.value().payload.size() == 3 + 125);
        CHECK(oneRoster.value().payload[0] == 0x34);
        CHECK(oneRoster.value().payload[1] == 0x12);
        CHECK(oneRoster.value().payload[2] == 1);
        CHECK(oneRoster.value().payload[3] == 77);
    }

    repository.fail = true;
    const auto failedRoster = avatarList.Handle(avatarRequest);
    CHECK(failedRoster.ok());
    if (failedRoster.ok()) {
        CHECK(failedRoster.value().payload == ByteVector({0x34, 0x12, 0xFF}));
    }

    CHECK(!avatarList.Handle(Frame{kUserAvatarListRequest.wire, ByteVector{0}}).ok());
    CHECK(!avatarList.Handle(Frame{kS2SHeartbeatRequest.wire, {}}).ok());

    std::filesystem::remove(configPath);
    std::filesystem::remove(badServerIdPath);
    return FinishTests("TW2012CharacterServiceTests");
}
