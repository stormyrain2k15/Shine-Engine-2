#include "TW2012/Zone/WorldInteraction.h"

#include "Protocol/TW2012/Opcodes.h"

#include <algorithm>

namespace Shine::TW2012::Zone {
namespace {

void WriteU16(ByteVector& output, std::size_t offset, std::uint16_t value) {
    output[offset] = static_cast<Byte>(value & 0xFFU);
    output[offset + 1U] = static_cast<Byte>((value >> 8U) & 0xFFU);
}

void WriteU32(ByteVector& output, std::size_t offset, std::uint32_t value) {
    output[offset] = static_cast<Byte>(value & 0xFFU);
    output[offset + 1U] = static_cast<Byte>((value >> 8U) & 0xFFU);
    output[offset + 2U] = static_cast<Byte>((value >> 16U) & 0xFFU);
    output[offset + 3U] = static_cast<Byte>((value >> 24U) & 0xFFU);
}

}

Result<std::uint16_t> ParseWorldObjectHandle(ByteView payload) {
    if (payload.size() != 2U) {
        return Result<std::uint16_t>::Failure(
            "world object interaction payload must contain exactly one uint16 handle");
    }
    return Result<std::uint16_t>::Success(
        static_cast<std::uint16_t>(payload[0]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(payload[1]) << 8U));
}

const VisibleWorldEntity* FindVisibleWorldEntity(
    std::span<const VisibleWorldEntity> entities,
    std::uint16_t handle) noexcept {
    const auto found = std::find_if(
        entities.begin(), entities.end(),
        [handle](const VisibleWorldEntity& entity) { return entity.handle == handle; });
    return found == entities.end() ? nullptr : &*found;
}

Result<Protocol::Frame> BuildTargetInfoFrame(const VisibleWorldEntity& entity) {
    using namespace Protocol::TW2012;

    if (entity.handle == 0U || entity.handle == 0xFFFFU) {
        return Result<Protocol::Frame>::Failure("target info requires a valid world object handle");
    }

    // Exact CN2012 TargetObject::to_SendInform emits 24 bytes total:
    // 2-byte opcode + 22-byte payload. The four DWORDs are the object's
    // current/max HP and current/max SP values. Newly presented entities start
    // at their source-defined maxima. The remaining byte and trailing WORD are
    // intentionally neutral until their exact TW2012 semantics are proven.
    ByteVector payload(22U, 0U);
    payload[0] = 0U;
    WriteU16(payload, 1U, entity.handle);
    WriteU32(payload, 3U, entity.spawn.maxHp);
    WriteU32(payload, 7U, entity.spawn.maxHp);
    WriteU32(payload, 11U, entity.spawn.maxSp);
    WriteU32(payload, 15U, entity.spawn.maxSp);
    payload[19U] = 0U;
    WriteU16(payload, 20U, 0U);

    return Result<Protocol::Frame>::Success(
        Protocol::Frame{kBattleTargetInfo.wire, std::move(payload)});
}

Protocol::Frame BuildNpcMenuOpenFrame(std::uint16_t handle) {
    using namespace Protocol::TW2012;
    ByteVector payload(2U, 0U);
    WriteU16(payload, 0U, handle);
    return Protocol::Frame{kNpcMenuOpen.wire, std::move(payload)};
}

}
