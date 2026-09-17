#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Ara2016/WorldHandoffPackets.h"
#include "Protocol/FrameCodec.h"

#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

namespace Shine::TW2012::Login {

struct AraTransferWireRequest {
    Protocol::Ara2016::WillLoginRequest request;
    Protocol::Frame frame;
};

[[nodiscard]] inline Result<AraTransferWireRequest> BuildAraWillLoginFrame(
    std::uint8_t worldId,
    std::uint16_t clientHandle,
    std::uint32_t userNo,
    std::string_view userId,
    std::string_view spawnApps,
    const std::array<Byte, Protocol::Ara2016::kWorldValidationWidth>& validation) {
    Protocol::Ara2016::WillLoginRequest request{
        .clientHandle = clientHandle,
        .worldId = worldId,
        .userNo = userNo,
        .userId = std::string(userId),
        .validation = validation,
        .spawnApps = std::string(spawnApps),
    };

    auto payload = Protocol::Ara2016::EncodeWillLoginRequest(request);
    if (!payload.ok()) {
        return Result<AraTransferWireRequest>::Failure(payload.error());
    }

    return Result<AraTransferWireRequest>::Success(AraTransferWireRequest{
        .request = std::move(request),
        .frame = Protocol::Frame{
            Protocol::Ara2016::kWillLoginRequestWire,
            std::move(payload).value(),
        },
    });
}

[[nodiscard]] inline bool SameAraWillLoginRequest(
    const Protocol::Ara2016::WillLoginRequest& left,
    const Protocol::Ara2016::WillLoginRequest& right) noexcept {
    return left.clientHandle == right.clientHandle &&
           left.worldId == right.worldId &&
           left.userNo == right.userNo &&
           left.userId == right.userId &&
           left.validation == right.validation &&
           left.spawnApps == right.spawnApps;
}

[[nodiscard]] inline Result<ByteVector> ValidateAraWillLoginAck(
    const Protocol::Ara2016::WillLoginRequest& expected,
    ByteView payload) {
    auto decoded = Protocol::Ara2016::DecodeWillLoginAck(payload);
    if (!decoded.ok()) {
        return Result<ByteVector>::Failure(decoded.error());
    }
    if (!decoded.value().ok) {
        return Result<ByteVector>::Failure("Ara 2016 WILLLOGIN_ACK rejected transfer");
    }
    if (!SameAraWillLoginRequest(decoded.value().request, expected)) {
        return Result<ByteVector>::Failure("Ara 2016 WILLLOGIN_ACK request mismatch");
    }

    return Result<ByteVector>::Success(
        ByteVector(expected.validation.begin(), expected.validation.end()));
}

}
