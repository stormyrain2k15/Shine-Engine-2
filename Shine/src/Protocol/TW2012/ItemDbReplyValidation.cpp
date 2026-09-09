#include "Protocol/TW2012/ItemDbPackets.h"

namespace Shine::Protocol::TW2012 {
namespace {

bool SameRoute(const ZoneRouteHeader& left, const ZoneRouteHeader& right) noexcept {
    return left.playerHandle == right.playerHandle &&
           left.registrationNumber == right.registrationNumber;
}

Result<ItemDbRelocateReply> ValidateCorrelation(
    const ItemDbRelocateRequest& request,
    const ZoneRouteHeader& route,
    std::uint16_t lockIndex,
    bool success,
    std::uint16_t error) {
    if (!SameRoute(request.route, route)) {
        return Result<ItemDbRelocateReply>::Failure(
            "TW2012 ITEMDB relocation reply route does not match request");
    }
    if (request.lockIndex != lockIndex) {
        return Result<ItemDbRelocateReply>::Failure(
            "TW2012 ITEMDB relocation reply lock index does not match request");
    }
    return Result<ItemDbRelocateReply>::Success(ItemDbRelocateReply{
        .success = success,
        .error = error,
    });
}

}

Result<ItemDbRelocateReply> ValidateItemDbRelocateReply(
    const ItemDbRelocateRequest& request,
    const Frame& frame) {
    if (frame.opcode == kItemDbRelocateSuccessAck.wire) {
        auto decoded = DecodeItemDbRelocateSuccessAck(frame.payload);
        if (!decoded.ok()) {
            return Result<ItemDbRelocateReply>::Failure(decoded.error());
        }
        return ValidateCorrelation(
            request,
            decoded.value().route,
            decoded.value().lockIndex,
            true,
            0U);
    }

    if (frame.opcode == kItemDbRelocateFailureAck.wire) {
        auto decoded = DecodeItemDbRelocateFailureAck(frame.payload);
        if (!decoded.ok()) {
            return Result<ItemDbRelocateReply>::Failure(decoded.error());
        }
        return ValidateCorrelation(
            request,
            decoded.value().route,
            decoded.value().lockIndex,
            false,
            decoded.value().error);
    }

    return Result<ItemDbRelocateReply>::Failure(
        "TW2012 ITEMDB relocation reply opcode is not 0x3429 or 0x342A");
}

}
