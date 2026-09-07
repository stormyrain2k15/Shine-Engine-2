#include "Protocol/TW2012/BriefInfoPackets.h"

#include <limits>

namespace Shine::Protocol::TW2012 {
namespace {

void AppendU16(ByteVector& out, std::uint16_t value) {
    out.push_back(static_cast<Byte>(value & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
}

void AppendU32(ByteVector& out, std::uint32_t value) {
    out.push_back(static_cast<Byte>(value & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<Byte>((value >> 24U) & 0xFFU));
}

}

ByteVector EncodeBriefInfoRegenMob(const BriefInfoRegenMob& mob) {
    ByteVector out;
    out.reserve(kBriefInfoRegenMobSize);
    AppendU16(out, mob.handle);
    out.push_back(mob.mode);
    AppendU16(out, mob.mobId);
    AppendU32(out, mob.x);
    AppendU32(out, mob.y);
    out.push_back(mob.direction);
    out.push_back(mob.flagState);
    out.insert(out.end(), mob.flag.begin(), mob.flag.end());
    out.insert(out.end(), mob.animation.begin(), mob.animation.end());
    return out;
}

Result<ByteVector> EncodeBriefInfoMobBatch(std::span<const BriefInfoRegenMob> mobs) {
    if (mobs.size() > std::numeric_limits<std::uint8_t>::max()) {
        return Result<ByteVector>::Failure("BriefInfo mob batch exceeds u8 mob count");
    }

    ByteVector out;
    out.reserve(1U + mobs.size() * kBriefInfoRegenMobSize);
    out.push_back(static_cast<Byte>(mobs.size()));
    for (const auto& mob : mobs) {
        auto encoded = EncodeBriefInfoRegenMob(mob);
        if (encoded.size() != kBriefInfoRegenMobSize) {
            return Result<ByteVector>::Failure("BriefInfo regen-mob encoder produced wrong size");
        }
        out.insert(out.end(), encoded.begin(), encoded.end());
    }
    return Result<ByteVector>::Success(std::move(out));
}

}
