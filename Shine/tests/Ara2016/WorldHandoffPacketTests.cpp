#include "TestSupport.h"
#include "Protocol/Ara2016/WorldHandoffPackets.h"
#include "TW2012/Login/AraTransferWire.h"
#include "TW2012/WorldManager/Config.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>

namespace {
namespace ARA = Shine::Protocol::Ara2016;
namespace ROUTE = Shine::TW2012::Login;

std::array<Shine::Byte, ARA::kWorldValidationWidth> Validation() {
    std::array<Shine::Byte, ARA::kWorldValidationWidth> validation{};
    for (std::size_t i = 0; i < validation.size(); ++i) {
        validation[i] = static_cast<Shine::Byte>(i + 1);
    }
    return validation;
}
}

int main() {
    using namespace Shine;

    static_assert(ARA::kWillLoginRequestWire == 0x0C0D);
    static_assert(ARA::kWillLoginAckWire == 0x0C0E);
    static_assert(ARA::kLoginWorldRequestWire == 0x0C0F);
    static_assert(ARA::kWillLoginUserIdWidth == 256);
    static_assert(ARA::kWorldValidationWidth == 64);
    static_assert(ARA::kSpawnAppsWidth == 20);
    static_assert(ARA::kWillLoginRequestPayloadSize == 347);
    static_assert(ARA::kWillLoginAckPayloadSize == 348);
    static_assert(ARA::kLoginWorldRequestPayloadSize == 320);
    static_assert(ARA::kWillLoginUserIdOffset == 7);
    static_assert(ARA::kWillLoginValidationOffset == 263);
    static_assert(ARA::kWillLoginSpawnAppsOffset == 327);
    static_assert(ARA::kWillLoginAckOkOffset == 347);
    static_assert(ARA::kLoginWorldValidationOffset == 256);
    static_assert(Shine::TW2012::WorldManager::ClientProfile::Ara2016 !=
                  Shine::TW2012::WorldManager::ClientProfile::TW2012);

    const auto validation = Validation();
    const ARA::WillLoginRequest request{
        .clientHandle = 0x4321,
        .worldId = 3,
        .userNo = 0x78563412,
        .userId = "aqua2",
        .validation = validation,
        .spawnApps = "Original",
    };

    auto encodedRequest = ARA::EncodeWillLoginRequest(request);
    CHECK(encodedRequest.ok());
    if (encodedRequest.ok()) {
        const auto& bytes = encodedRequest.value();
        CHECK(bytes.size() == ARA::kWillLoginRequestPayloadSize);
        CHECK(bytes[0] == 0x21);
        CHECK(bytes[1] == 0x43);
        CHECK(bytes[2] == 3);
        CHECK(bytes[3] == 0x12);
        CHECK(bytes[4] == 0x34);
        CHECK(bytes[5] == 0x56);
        CHECK(bytes[6] == 0x78);
        CHECK(std::equal(request.userId.begin(), request.userId.end(),
                         bytes.begin() + ARA::kWillLoginUserIdOffset));
        CHECK(bytes[ARA::kWillLoginUserIdOffset + request.userId.size()] == 0);
        CHECK(std::equal(validation.begin(), validation.end(),
                         bytes.begin() + ARA::kWillLoginValidationOffset));
        CHECK(std::equal(request.spawnApps.begin(), request.spawnApps.end(),
                         bytes.begin() + ARA::kWillLoginSpawnAppsOffset));
        CHECK(bytes[ARA::kWillLoginSpawnAppsOffset + request.spawnApps.size()] == 0);

        auto decoded = ARA::DecodeWillLoginRequest(bytes);
        CHECK(decoded.ok());
        if (decoded.ok()) {
            CHECK(decoded.value().clientHandle == request.clientHandle);
            CHECK(decoded.value().worldId == request.worldId);
            CHECK(decoded.value().userNo == request.userNo);
            CHECK(decoded.value().userId == request.userId);
            CHECK(decoded.value().validation == request.validation);
            CHECK(decoded.value().spawnApps == request.spawnApps);
        }

        auto ack = ARA::EncodeWillLoginAck(request, true);
        CHECK(ack.ok());
        if (ack.ok()) {
            CHECK(ack.value().size() == ARA::kWillLoginAckPayloadSize);
            CHECK(std::equal(bytes.begin(), bytes.end(), ack.value().begin()));
            CHECK(ack.value()[ARA::kWillLoginAckOkOffset] == 1);
            auto decodedAck = ARA::DecodeWillLoginAck(ack.value());
            CHECK(decodedAck.ok());
            if (decodedAck.ok()) {
                CHECK(decodedAck.value().ok);
                CHECK(decodedAck.value().request.userId == request.userId);
                CHECK(decodedAck.value().request.validation == validation);
                CHECK(decodedAck.value().request.spawnApps == request.spawnApps);
            }
        }
    }

    CHECK(!ARA::DecodeWillLoginRequest(ByteVector(346, 0)).ok());
    CHECK(!ARA::DecodeWillLoginRequest(ByteVector(348, 0)).ok());
    CHECK(!ARA::DecodeWillLoginAck(ByteVector(347, 0)).ok());
    CHECK(!ARA::DecodeWillLoginAck(ByteVector(349, 0)).ok());

    auto tooLongUser = request;
    tooLongUser.userId.assign(ARA::kWillLoginUserIdWidth + 1, 'u');
    CHECK(!ARA::EncodeWillLoginRequest(tooLongUser).ok());
    auto tooLongSpawn = request;
    tooLongSpawn.spawnApps.assign(ARA::kSpawnAppsWidth + 1, 's');
    CHECK(!ARA::EncodeWillLoginRequest(tooLongSpawn).ok());

    auto routed = ROUTE::BuildAraWillLoginFrame(
        request.worldId,
        request.clientHandle,
        request.userNo,
        request.userId,
        request.spawnApps,
        validation);
    CHECK(routed.ok());
    if (routed.ok()) {
        CHECK(routed.value().request.clientHandle == request.clientHandle);
        CHECK(routed.value().request.worldId == request.worldId);
        CHECK(routed.value().request.userNo == request.userNo);
        CHECK(routed.value().request.userId == request.userId);
        CHECK(routed.value().request.spawnApps == request.spawnApps);
        CHECK(routed.value().request.validation == validation);
        CHECK(routed.value().frame.opcode == ARA::kWillLoginRequestWire);
        CHECK(routed.value().frame.payload.size() == ARA::kWillLoginRequestPayloadSize);

        auto routedDecoded = ARA::DecodeWillLoginRequest(routed.value().frame.payload);
        CHECK(routedDecoded.ok());
        if (routedDecoded.ok()) {
            CHECK(routedDecoded.value().spawnApps == "Original");
            CHECK(routedDecoded.value().validation == validation);
        }

        auto routedAck = ARA::EncodeWillLoginAck(routed.value().request, true);
        CHECK(routedAck.ok());
        if (routedAck.ok()) {
            auto accepted = ROUTE::ValidateAraWillLoginAck(
                routed.value().request,
                routedAck.value());
            CHECK(accepted.ok());
            if (accepted.ok()) {
                CHECK(accepted.value() == ByteVector(validation.begin(), validation.end()));
            }
        }

        auto negativeAck = ARA::EncodeWillLoginAck(routed.value().request, false);
        CHECK(negativeAck.ok());
        if (negativeAck.ok()) {
            CHECK(!ROUTE::ValidateAraWillLoginAck(
                routed.value().request,
                negativeAck.value()).ok());
        }

        auto changed = routed.value().request;
        changed.spawnApps = "Different";
        auto changedAck = ARA::EncodeWillLoginAck(changed, true);
        CHECK(changedAck.ok());
        if (changedAck.ok()) {
            CHECK(!ROUTE::ValidateAraWillLoginAck(
                routed.value().request,
                changedAck.value()).ok());
        }
    }

    const ARA::LoginWorldRequest loginWorld{
        .userId = "aqua2",
        .validation = validation,
    };
    auto encodedLoginWorld = ARA::EncodeLoginWorldRequest(loginWorld);
    CHECK(encodedLoginWorld.ok());
    if (encodedLoginWorld.ok()) {
        CHECK(encodedLoginWorld.value().size() == ARA::kLoginWorldRequestPayloadSize);
        CHECK(std::equal(loginWorld.userId.begin(), loginWorld.userId.end(),
                         encodedLoginWorld.value().begin()));
        CHECK(encodedLoginWorld.value()[loginWorld.userId.size()] == 0);
        CHECK(std::equal(validation.begin(), validation.end(),
                         encodedLoginWorld.value().begin() + ARA::kLoginWorldValidationOffset));
        auto decoded = ARA::ParseLoginWorldRequest(encodedLoginWorld.value());
        CHECK(decoded.ok());
        if (decoded.ok()) {
            CHECK(decoded.value().userId == loginWorld.userId);
            CHECK(decoded.value().validation == validation);
        }
    }

    CHECK(!ARA::ParseLoginWorldRequest(ByteVector(319, 0)).ok());
    CHECK(!ARA::ParseLoginWorldRequest(ByteVector(321, 0)).ok());
    auto tooLongLoginWorld = loginWorld;
    tooLongLoginWorld.userId.assign(ARA::kWillLoginUserIdWidth + 1, 'u');
    CHECK(!ARA::EncodeLoginWorldRequest(tooLongLoginWorld).ok());

    return FinishTests("Ara2016WorldHandoffPacketTests");
}
