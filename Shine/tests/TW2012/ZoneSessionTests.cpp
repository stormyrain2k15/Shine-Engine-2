#include "TestSupport.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/XorCipher.h"
#include "TW2012/Zone/MapLoginParameterData.h"
#include "TW2012/Zone/PlayerSession.h"

#include <filesystem>
#include <fstream>

using namespace Shine;
using namespace Shine::Protocol;
using namespace Shine::Protocol::TW2012;
using Shine::TW2012::Zone::BuildMapLoginParameterData;
using Shine::TW2012::Zone::PlayerSession;

namespace {
ByteVector EncryptClientFrame(std::uint16_t seed, const Frame& frame) {
    auto encoded = EncodeFrame(frame);
    CHECK(encoded.ok());
    if (!encoded.ok()) return {};

    auto bytes = std::move(encoded).value();
    const auto probe = ProbeFrame(bytes);
    CHECK(probe.status == FrameProbeStatus::Ready);
    XorCipher cipher(seed);
    cipher.Apply(MutableByteView(bytes).subspan(probe.prefixBytes, probe.bodyBytes));
    return bytes;
}

std::uint32_t ReadU32(const std::array<Byte, kMapLoginAckParameterSize>& bytes, std::size_t offset) {
    return static_cast<std::uint32_t>(bytes[offset]) |
        (static_cast<std::uint32_t>(bytes[offset + 1]) << 8U) |
        (static_cast<std::uint32_t>(bytes[offset + 2]) << 16U) |
        (static_cast<std::uint32_t>(bytes[offset + 3]) << 24U);
}

std::uint64_t ReadU64(const std::array<Byte, kMapLoginAckParameterSize>& bytes, std::size_t offset) {
    return static_cast<std::uint64_t>(ReadU32(bytes, offset)) |
        (static_cast<std::uint64_t>(ReadU32(bytes, offset + 4)) << 32U);
}
}

int main() {
    constexpr std::uint16_t seed = 42;
    PlayerSession session(seed);

    auto started = session.Start();
    CHECK(started.ok());
    if (started.ok()) {
        CHECK(started.value() == ByteVector({0x04, 0x07, 0x08, 0x2A, 0x00}));
        CHECK(session.seeded());
    }

    const Frame mapLogin{kMapLoginRequest.wire, ByteVector{0xAA, 0xBB, 0xCC}};
    auto encryptedMapLogin = EncryptClientFrame(seed, mapLogin);

    const ByteView firstHalf(encryptedMapLogin.data(), 2);
    auto partial = session.Push(firstHalf);
    CHECK(partial.ok());
    if (partial.ok()) {
        CHECK(partial.value().outboundBytes.empty());
        CHECK(partial.value().frames.empty());
    }

    const ByteView secondHalf(
        encryptedMapLogin.data() + 2,
        encryptedMapLogin.size() - 2);
    auto decoded = session.Push(secondHalf);
    CHECK(decoded.ok());
    if (decoded.ok()) {
        CHECK(decoded.value().outboundBytes.empty());
        CHECK(decoded.value().frames.size() == 1);
        if (decoded.value().frames.size() == 1) {
            CHECK(decoded.value().frames[0].opcode == kMapLoginRequest.wire);
            CHECK(decoded.value().frames[0].payload == mapLogin.payload);
        }
    }

    PlayerSession notStarted(seed);
    auto beforeStart = notStarted.Push(encryptedMapLogin);
    CHECK(!beforeStart.ok());

    const auto root = std::filesystem::temp_directory_path() / "shine-tw2012-maplogin-param-test";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    {
        std::ofstream chrCommon(root / "ChrCommon.txt");
        chrCommon << "#table StatTable\n";
        chrCommon << "#columnname Level NextExp dummy\n";
        chrCommon << "#record 125 9480569032 0\n";
        chrCommon << "#record 126 9543053437 0\n";
    }
    {
        std::ofstream param(root / "ParamWarrockServer.txt");
        param << "#table Param\n";
        param << "#record 126 199 190 338 125 271 249 1896 189 426 3119 271 539 "
                 "0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1131 1397 21 63\n";
    }

    CharacterBaseData base;
    base.level = 126;
    base.strength = 4;
    base.constitute = 5;
    base.dexterity = 6;
    base.intelligence = 160;
    base.mentalPower = 25;
    CharacterShapeData shape;
    shape.classId = 19;

    auto parameter = BuildMapLoginParameterData(root, base, shape);
    CHECK(parameter.ok());
    if (parameter.ok()) {
        const auto& p = parameter.value();
        CHECK(ReadU64(p, 0x00) == 9480569032ULL);
        CHECK(ReadU64(p, 0x08) == 9543053437ULL);
        CHECK(ReadU32(p, 0x10) == 199U);
        CHECK(ReadU32(p, 0x14) == 203U);
        CHECK(ReadU32(p, 0x18) == 190U);
        CHECK(ReadU32(p, 0x1C) == 195U);
        CHECK(ReadU32(p, 0x20) == 271U);
        CHECK(ReadU32(p, 0x24) == 277U);
        CHECK(ReadU32(p, 0x28) == 338U);
        CHECK(ReadU32(p, 0x2C) == 498U);
        CHECK(ReadU32(p, 0x30) == 0U);
        CHECK(ReadU32(p, 0x34) == 0U);
        CHECK(ReadU32(p, 0x38) == 249U);
        CHECK(ReadU32(p, 0x3C) == 274U);
        CHECK(ReadU32(p, 0x90) == 1136U);
        CHECK(ReadU32(p, 0x94) == 1422U);
        CHECK(ReadU32(p, 0x98) == 0U);
        CHECK(ReadU32(p, 0x9C) == 189U);
        CHECK(ReadU32(p, 0xA0) == 271U);
        CHECK(ReadU32(p, 0xA4) == 0U);
        CHECK(ReadU32(p, 0xE0) == 0U);
    }
    std::filesystem::remove_all(root);

    return FinishTests("TW2012ZoneSessionTests");
}
