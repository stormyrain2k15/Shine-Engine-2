#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TAW2009/LoginPackets.h"
#include "Protocol/TW2012/LoginPackets.h"
#include "TW2012/FakeAccountRepository.h"
#include "TW2012/FakeConnection.h"
#include "TW2012/FakeWorldTransferBroker.h"
#include "TW2012/Login/Session.h"
#include "TW2012/Login/WorldDirectory.h"
#include "TW2012/WorldManager/TransferRegistry.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

namespace {

Shine::Protocol::Frame DecodeSent(const Shine::ByteVector& bytes) {
    auto decoded = Shine::Protocol::DecodeFrame(bytes);
    CHECK(decoded.ok());
    return decoded.ok() ? decoded.value() : Shine::Protocol::Frame{};
}

Shine::ByteVector TAWLoginPayload(
    const std::string& username,
    const std::string& password) {
    namespace TAW = Shine::Protocol::TAW2009;
    Shine::ByteVector payload(TAW::kLoginPayloadSize, 0);
    std::copy(username.begin(), username.end(), payload.begin());
    std::copy(
        password.begin(),
        password.end(),
        payload.begin() + static_cast<std::ptrdiff_t>(TAW::kLoginUserIdWidth));
    return payload;
}

}

int main() {
    using namespace Shine;
    namespace TAW = Shine::Protocol::TAW2009;
    namespace TW = Shine::Protocol::TW2012;

    const ByteVector capturedLoginWorld{
        0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00};

    CHECK(TAW::kLoginWorldUserIdWidth == 18);
    CHECK(TAW::kLoginWorldPayloadSize == 20);

    auto captured = TAW::ParseLoginWorldRequest(capturedLoginWorld);
    CHECK(captured.ok());
    if (captured.ok()) {
        CHECK(captured.value().userId.size() == 18);
        CHECK(captured.value().userId[0] == 0x01);
        CHECK(captured.value().userId[17] == 0x00);
        CHECK(captured.value().validation == 1);
    }
    CHECK(!TAW::ParseLoginWorldRequest(ByteVector(19, 0)).ok());
    CHECK(!TAW::ParseLoginWorldRequest(ByteVector(21, 0)).ok());

    const ByteVector worldListBody{
        0x01,
        0x00,
        'S','w','e','e','t',' ','A','l','l','i','a','n','c','e',0x00,0x00,
        static_cast<Byte>(TW::WorldStatus::Low)};
    CHECK(worldListBody.size() == 19);
    auto loginAck = TAW::EncodeLoginAck("test", worldListBody);
    CHECK(loginAck.ok());
    if (loginAck.ok()) {
        CHECK(loginAck.value().size() == 37);
        CHECK(loginAck.value()[0] == 't');
        CHECK(loginAck.value()[1] == 'e');
        CHECK(loginAck.value()[2] == 's');
        CHECK(loginAck.value()[3] == 't');
        CHECK(std::all_of(
            loginAck.value().begin() + 4,
            loginAck.value().begin() + 18,
            [](Byte value) { return value == 0; }));
        CHECK(loginAck.value()[18] == 1);
        CHECK(loginAck.value()[19] == 0);
    }

    {
        using namespace Shine::TW2012;
        using namespace Shine::TW2012::Tests;

        FakeConnection connection;
        FakeAccountRepository accounts;
        accounts.next = Login::AuthResult{Login::AuthStatus::Accepted, 3};
        FakeWorldTransferBroker transfers;
        transfers.endpoint = Login::WorldEndpoint{
            0, TW::WorldStatus::Low, "127.0.0.1", 9110};
        std::uint32_t randState = 0x12345678U;
        const auto validation = TW::GenerateTransferValidation(0x0456, randState);
        transfers.nextValidation.assign(validation.begin(), validation.end());

        Login::WorldDirectory worlds({TW::WorldEntry{
            0, "Sweet Alliance", TW::WorldStatus::Low}});

        Login::Session session(
            connection,
            accounts,
            worlds,
            291,
            {},
            &transfers,
            0x1234);
        session.OnConnected();
        session.OnFrame(Protocol::Frame{
            TAW::kLoginRequestWire,
            TAWLoginPayload("test", "test")});

        CHECK(session.authenticated());
        CHECK(!connection.closed);
        auto ack = DecodeSent(connection.sent.back());
        CHECK(ack.opcode == TAW::kLoginAckWire);
        CHECK(ack.payload.size() == 37);
        if (ack.payload.size() == 37) {
            CHECK(ack.payload[0] == 't');
            CHECK(ack.payload[1] == 'e');
            CHECK(ack.payload[2] == 's');
            CHECK(ack.payload[3] == 't');
            CHECK(ack.payload[18] == 1);
            CHECK(ack.payload[19] == 0);
        }

        session.OnFrame(Protocol::Frame{
            TAW::kWorldSelectRequestWire,
            ByteVector{0}});
        CHECK(!connection.closed);
        ack = DecodeSent(connection.sent.back());
        CHECK(ack.opcode == TAW::kWorldSelectAckWire);
        CHECK(ack.payload.size() == TAW::kWorldSelectAckPayloadSize);
        if (ack.payload.size() == TAW::kWorldSelectAckPayloadSize) {
            CHECK(ack.payload[19] == 0x56);
            CHECK(ack.payload[20] == 0x04);
        }
        CHECK(transfers.lastClientHandle == 0x1234);
    }

    {
        namespace WM = Shine::TW2012::WorldManager;

        std::uint32_t randState = 0x31415926U;
        const auto validation = TW::GenerateTransferValidation(1, randState);
        const TW::WillLoginRequest stored{
            .clientHandle = 0x1234,
            .worldId = 0,
            .userNo = 3,
            .userId = TW::PackLoginUserId("test"),
            .validation = validation,
        };

        ByteVector requestBytes(20, 0);
        requestBytes[0] = 't';
        requestBytes[1] = 'e';
        requestBytes[2] = 's';
        requestBytes[3] = 't';
        requestBytes[18] = 0x01;
        requestBytes[19] = 0x00;

        WM::TransferRegistry exactTransfers;
        CHECK(exactTransfers.Add(stored));
        auto request = TAW::ParseLoginWorldRequest(requestBytes);
        CHECK(request.ok());
        if (request.ok()) {
            auto wrongValidation = request.value();
            wrongValidation.validation = 2;
            CHECK(!exactTransfers.Consume(wrongValidation).has_value());
            CHECK(exactTransfers.size() == 1);

            auto wrongUser = request.value();
            wrongUser.userId[0] = 'x';
            CHECK(!exactTransfers.Consume(wrongUser).has_value());
            CHECK(exactTransfers.size() == 1);

            CHECK(exactTransfers.Consume(request.value()).value_or(0) == 3);
            CHECK(exactTransfers.size() == 0);
        }

        WM::TransferRegistry normalizedTransfers;
        normalizedTransfers.SetTAW2009CompactEnabled(true);
        CHECK(normalizedTransfers.Add(stored));
        auto normalized = TW::ParseLoginWorldRequest(requestBytes);
        CHECK(normalized.ok());
        if (normalized.ok()) {
            CHECK(normalized.value().wireForm == TW::LoginWorldWireForm::TAW2009Validation);
            CHECK(normalized.value().transferSlot == 1);
            CHECK(normalized.value().userId == stored.userId);
            CHECK(normalizedTransfers.Consume(normalized.value()).value_or(0) == 3);
            CHECK(normalizedTransfers.size() == 0);
        }
    }

    return FinishTests("TAW2009LiveCaptureRegressionTests");
}
