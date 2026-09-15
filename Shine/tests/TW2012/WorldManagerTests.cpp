#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/Shine2005/LoginPackets.h"
#include "Protocol/TW2012/ClientRequestTrace.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "Protocol/TW2012/MiscPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/Login/WorldDirectory.h"
#include "TW2012/WorldManager/CharacterServiceHandshake.h"
#include "TW2012/WorldManager/Config.h"
#include "TW2012/WorldManager/TransferRegistry.h"

#include <filesystem>
#include <fstream>
#include <vector>

namespace {
Shine::ByteVector OracleTransferGuid() {
    return Shine::ByteVector{
        0x8F,0x08,0x81,0x7B,0x59,0x63,0x7C,0x7A,0x02,0x57,0xD0,0x71,0xB3,0x0D,0xD1,0x3C,
        0x17,0x10,0x95,0x79,0x98,0x43,0xCC,0x00,0x6B,0x2B,0x0A,0x29,0x23,0x0B,0xA8,0x19,
        0x9B,0x3E,0x69,0x51,0x7C,0x7A,0x80,0x67,0xAA,0x01,0xB9,0x01,0x59,0x7F,0xC0,0x10,
        0xA3,0x72,0xE7,0x2B,0xC5,0x3F,0xDA,0x6F,0x7F,0x5C,0x18,0x20,0x21,0x78,0x3F,0x57};
}
}

int main() {
    using namespace Shine::Protocol::TW2012;

    CHECK(kGameTimeRequest.wire == 0x080D);
    CHECK(kGameTimeAck.wire == 0x080E);
    const auto gameTime = EncodeGameTimeAck(20, 25, 17);
    CHECK(gameTime.size() == 3);
    CHECK(gameTime[0] == 20);
    CHECK(gameTime[1] == 25);
    CHECK(gameTime[2] == 17);

    const Shine::Protocol::Frame timeFrame{kGameTimeAck.wire, gameTime};
    const auto encodedTimeFrame = Shine::Protocol::EncodeFrame(timeFrame);
    CHECK(encodedTimeFrame.ok());
    if (encodedTimeFrame.ok()) {
        CHECK(FormatServerTransmitTrace(timeFrame, encodedTimeFrame.value()) ==
              "SERVER TX opcode=0x080E payload=3 raw=05-0E-08-14-19-11");
    }

    const Shine::ByteVector bkLoginWorldPayload{
        't','e','s','t',0,0,0,0,0,0,0,0,0,0,0,0,0x01,0x00};
    const auto bkLoginWorld = ParseLoginWorldRequest(bkLoginWorldPayload);
    CHECK(bkLoginWorld.ok());
    if (bkLoginWorld.ok()) {
        CHECK(bkLoginWorld.value().wireForm == LoginWorldWireForm::BK2006CompactSlot);
        CHECK(bkLoginWorld.value().userId[0] == 't');
        CHECK(bkLoginWorld.value().userId[3] == 't');
        CHECK(bkLoginWorld.value().userId[16] == 0);
        CHECK(bkLoginWorld.value().userId[17] == 0);
        CHECK(bkLoginWorld.value().transferSlot == 1);
    }
    CHECK(!ParseLoginWorldRequest(Shine::ByteVector(17, 0)).ok());
    CHECK(!ParseLoginWorldRequest(Shine::ByteVector(19, 0)).ok());

    const Shine::ByteVector shineLoginWorldPayload{
        't','e','s','t',0,0,0,0,0,0,0,0,0,0,0,0,0x07,0x00};
    const auto shineLoginWorld =
        Shine::Protocol::Shine2005::ParseLoginWorldRequest(shineLoginWorldPayload);
    CHECK(shineLoginWorld.ok());
    if (shineLoginWorld.ok()) {
        CHECK(shineLoginWorld.value().userId[0] == 't');
        CHECK(shineLoginWorld.value().userId[3] == 't');
        CHECK(shineLoginWorld.value().clientHandle == 7);
    }
    CHECK(!Shine::Protocol::Shine2005::ParseLoginWorldRequest(Shine::ByteVector(17, 0)).ok());
    CHECK(!Shine::Protocol::Shine2005::ParseLoginWorldRequest(Shine::ByteVector(19, 0)).ok());

    Shine::TW2012::Login::WorldDirectory directory({Shine::Protocol::TW2012::WorldEntry{
        0, "Sweet Alliance", Shine::Protocol::TW2012::WorldStatus::Empty}});
    auto offline = directory.snapshot();
    CHECK(offline.size() == 1);
    if (!offline.empty()) {
        CHECK(offline[0].status == Shine::Protocol::TW2012::WorldStatus::Offline);
    }
    CHECK(directory.SetStatus(0, Shine::Protocol::TW2012::WorldStatus::Low));
    auto live = directory.snapshot();
    CHECK(live.size() == 1);
    if (!live.empty()) {
        CHECK(live[0].status == Shine::Protocol::TW2012::WorldStatus::Low);
    }
    CHECK(!directory.SetStatus(99, Shine::Protocol::TW2012::WorldStatus::Low));

    using namespace Shine::TW2012::WorldManager;
    const auto path = std::filesystem::temp_directory_path() / "shine-tw2012-wm.toml";
    {
        std::ofstream out(path, std::ios::trunc);
        out << "login_address = \"127.0.0.1\"\n"
            << "login_world_port = 9017\n"
            << "login_s2s_port = 9015\n"
            << "world_id = 0\n"
            << "status = 2\n"
            << "player_bind_address = \"127.0.0.1\"\n"
            << "player_host = \"127.0.0.1\"\n"
            << "player_port = 9110\n"
            << "character_host = \"127.0.0.1\"\n"
            << "character_port = 9100\n"
            << "zone_host = \"127.0.0.1\"\n"
            << "zone_port = 9120\n"
            << "zone_service_bind_address = \"127.0.0.1\"\n"
            << "zone_service_port = 9115\n";
    }
    auto config = LoadConfig(path);
    CHECK(config.ok());
    if (config.ok()) {
        CHECK(config.value().loginWorldPort == 9017);
        CHECK(config.value().loginS2SPort == 9015);
        CHECK(config.value().worldId == 0);
        CHECK(config.value().status == 2);
        CHECK(config.value().playerHost == "127.0.0.1");
        CHECK(config.value().playerPort == 9110);
        CHECK(config.value().characterHost == "127.0.0.1");
        CHECK(config.value().characterPort == 9100);
        CHECK(config.value().zoneHost == "127.0.0.1");
        CHECK(config.value().zonePort == 9120);
        CHECK(config.value().zoneServiceBindAddress == "127.0.0.1");
        CHECK(config.value().zoneServicePort == 9115);
        CHECK(config.value().clientProfile == ClientProfile::TW2012);
        CHECK(std::string(ClientProfileName(config.value().clientProfile)) == "tw2012");
        CHECK(!config.value().suppressGameTimeAck);
    }

    {
        std::ofstream out(path, std::ios::trunc);
        out << "login_address = \"127.0.0.1\"\n"
            << "login_world_port = 9017\n"
            << "world_id = 0\n"
            << "status = 2\n"
            << "player_bind_address = \"127.0.0.1\"\n"
            << "player_host = \"127.0.0.1\"\n"
            << "player_port = 9110\n"
            << "client_profile = \"bk2006\"\n"
            << "diagnostic_suppress_gametime_ack = 1\n";
    }
    config = LoadConfig(path);
    CHECK(config.ok());
    if (config.ok()) {
        CHECK(config.value().loginS2SPort == 9015);
        CHECK(config.value().clientProfile == ClientProfile::BrightKingdom2006);
        CHECK(std::string(ClientProfileName(config.value().clientProfile)) == "bk2006");
        CHECK(config.value().suppressGameTimeAck);
        CHECK(config.value().zoneHost == "127.0.0.1");
        CHECK(config.value().zonePort == 9120);
        CHECK(config.value().zoneServiceBindAddress == "127.0.0.1");
        CHECK(config.value().zoneServicePort == 9115);
    }

    {
        std::ofstream out(path, std::ios::trunc);
        out << "client_profile = \"shine2005\"\n";
    }
    config = LoadConfig(path);
    CHECK(config.ok());
    if (config.ok()) {
        CHECK(config.value().clientProfile == ClientProfile::Shine2005);
        CHECK(std::string(ClientProfileName(config.value().clientProfile)) == "shine2005");
    }

    {
        std::ofstream out(path, std::ios::trunc);
        out << "diagnostic_suppress_gametime_ack = 2\n";
    }
    config = LoadConfig(path);
    CHECK(!config.ok());

    {
        std::ofstream out(path, std::ios::trunc);
        out << "client_profile = \"unknown\"\n";
    }
    config = LoadConfig(path);
    CHECK(!config.ok());
    std::filesystem::remove(path);

    CharacterServiceHandshake handshake(0);
    CHECK(!handshake.ready());
    CHECK(!handshake.OnFrame(Shine::Protocol::Frame{kS2SConnectionAck.wire, Shine::ByteVector{0, 0, 0}}).ok());

    const auto request = handshake.OnFrame(Shine::Protocol::Frame{kS2SConnectionReady.wire, {}});
    CHECK(request.ok());
    CHECK(!handshake.ready());
    if (request.ok()) {
        CHECK(request.value().has_value());
        if (request.value().has_value()) {
            const auto encoded = Shine::Protocol::EncodeFrame(*request.value());
            CHECK(encoded.ok());
            if (encoded.ok()) {
                CHECK(encoded.value() == Shine::ByteVector({
                    0x09, 0x02, 0x08, 0x00, 0x02, 0x05, 0x00, 0x00, 0x07, 0x00}));
            }
        }
    }
    CHECK(!handshake.OnFrame(Shine::Protocol::Frame{kS2SConnectionReady.wire, {}}).ok());

    const auto completed = handshake.OnFrame(
        Shine::Protocol::Frame{kS2SConnectionAck.wire, Shine::ByteVector{0, 0, 0}});
    CHECK(completed.ok());
    if (completed.ok()) CHECK(!completed.value().has_value());
    CHECK(handshake.ready());

    const auto heartbeatRequest = handshake.OnFrame(
        Shine::Protocol::Frame{kS2SHeartbeatRequest.wire, {}});
    CHECK(heartbeatRequest.ok());
    if (heartbeatRequest.ok()) {
        CHECK(heartbeatRequest.value().has_value());
        if (heartbeatRequest.value().has_value()) {
            CHECK(heartbeatRequest.value()->opcode == kS2SHeartbeatAck.wire);
            CHECK(heartbeatRequest.value()->payload.empty());
            const auto encoded = Shine::Protocol::EncodeFrame(*heartbeatRequest.value());
            CHECK(encoded.ok());
            if (encoded.ok()) {
                CHECK(encoded.value() == Shine::ByteVector({0x02, 0x05, 0x08}));
            }
        }
    }

    const auto heartbeatAck = handshake.OnFrame(
        Shine::Protocol::Frame{kS2SHeartbeatAck.wire, {} });
    CHECK(heartbeatAck.ok());
    if (heartbeatAck.ok()) CHECK(!heartbeatAck.value().has_value());

    CHECK(!handshake.OnFrame(
        Shine::Protocol::Frame{kS2SHeartbeatRequest.wire, Shine::ByteVector{0}}).ok());
    CHECK(!handshake.OnFrame(
        Shine::Protocol::Frame{kS2SConnectionAck.wire, Shine::ByteVector{0, 0, 0}}).ok());

    CharacterServiceHandshake malformedReady(0);
    CHECK(!malformedReady.OnFrame(
        Shine::Protocol::Frame{kS2SConnectionReady.wire, Shine::ByteVector{0}}).ok());
    CHECK(!malformedReady.ready());

    TransferRegistry transfers;
    std::uint32_t randState = 0x5A3C5A5FU;
    const auto validation = GenerateTransferValidation(1, randState);
    CHECK(Shine::ByteVector(validation.begin(), validation.end()) == OracleTransferGuid());
    const WillLoginRequest transfer{
        .clientHandle = 7,
        .worldId = 0,
        .userNo = 6,
        .userId = PackLoginUserId("test"),
        .validation = validation,
    };
    const LoginWorldRequest loginWorld{
        .wireForm = LoginWorldWireForm::TW2012FullValidation,
        .userId = transfer.userId,
        .validation = transfer.validation,
    };
    CHECK(transfers.Add(transfer));
    CHECK(transfers.size() == 1);
    CHECK(transfers.Find(loginWorld).value_or(0) == 6);

    auto wrongUser = loginWorld;
    wrongUser.userId[0] = 'X';
    CHECK(!transfers.Consume(wrongUser).has_value());
    CHECK(transfers.size() == 1);

    CHECK(transfers.Consume(loginWorld).value_or(0) == 6);
    CHECK(transfers.size() == 0);
    CHECK(!transfers.Consume(loginWorld).has_value());

    TransferRegistry bkTransfers;
    CHECK(bkLoginWorld.ok());
    if (bkLoginWorld.ok()) {
        CHECK(bkTransfers.Add(transfer));
        CHECK(!bkTransfers.Consume(bkLoginWorld.value()).has_value());
        CHECK(bkTransfers.size() == 1);
        bkTransfers.SetBK2006CompactEnabled(true);

        auto wrongBkUser = bkLoginWorld.value();
        wrongBkUser.userId[0] = 'X';
        CHECK(!bkTransfers.Consume(wrongBkUser).has_value());
        CHECK(bkTransfers.size() == 1);

        auto wrongBkSlot = bkLoginWorld.value();
        wrongBkSlot.transferSlot = 2;
        CHECK(!bkTransfers.Consume(wrongBkSlot).has_value());
        CHECK(bkTransfers.size() == 1);

        CHECK(bkTransfers.Consume(bkLoginWorld.value()).value_or(0) == 6);
        CHECK(bkTransfers.size() == 0);
    }

    TransferRegistry shineTransfers;
    CHECK(shineLoginWorld.ok());
    if (shineLoginWorld.ok()) {
        CHECK(shineTransfers.Add(transfer));

        auto wrongShineUser = shineLoginWorld.value();
        wrongShineUser.userId[0] = 'X';
        CHECK(!shineTransfers.Consume(wrongShineUser).has_value());
        CHECK(shineTransfers.size() == 1);

        auto wrongShineHandle = shineLoginWorld.value();
        wrongShineHandle.clientHandle = 8;
        CHECK(!shineTransfers.Consume(wrongShineHandle).has_value());
        CHECK(shineTransfers.size() == 1);

        CHECK(shineTransfers.Consume(shineLoginWorld.value()).value_or(0) == 6);
        CHECK(shineTransfers.size() == 0);
    }

    std::uint32_t secondState = 123;
    const auto replacementValidation = GenerateTransferValidation(1, secondState);
    const WillLoginRequest replacement{
        .clientHandle = 8,
        .worldId = 0,
        .userNo = 9,
        .userId = PackLoginUserId("other"),
        .validation = replacementValidation,
    };
    CHECK(transfers.Add(transfer));
    CHECK(transfers.Add(replacement));
    CHECK(transfers.size() == 1);
    const LoginWorldRequest replacementLogin{
        .wireForm = LoginWorldWireForm::TW2012FullValidation,
        .userId = replacement.userId,
        .validation = replacement.validation,
    };
    CHECK(transfers.Consume(replacementLogin).value_or(0) == 9);
    CHECK(!transfers.Find(loginWorld).has_value());

    return FinishTests("TW2012WorldManagerTests");
}
