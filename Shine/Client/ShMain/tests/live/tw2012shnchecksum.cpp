#include "tw2012shnchecksum.h"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using Shine::Byte;
using Shine::ByteVector;

constexpr std::array<const char*, 30> kProtectedFiles{{
    "AbState.shn", "ActiveSkill.shn", "CharacterTitleData.shn", "ChargedEffect.shn",
    "ClassName.shn", "Gather.shn", "GradeItemOption.shn", "ItemDismantle.shn",
    "ItemInfo.shn", "MapInfo.shn", "MiniHouse.shn", "MiniHouseFurniture.shn",
    "MiniHouseObjAni.shn", "MobInfo.shn", "PassiveSkill.shn", "Riding.shn",
    "SubAbState.shn", "UpgradeInfo.shn", "WeaponAttrib.shn", "WeaponTitleData.shn",
    "MiniHouseFurnitureObjEffect.shn", "MiniHouseEndure.shn", "DiceDividind.shn",
    "ActionViewInfo.shn", "AuctionCost.shn", "AuctionLimit.shn", "AuctionPeriod.shn",
    "MapLinkPoint.shn", "MapWayPoint.shn", "PVPNoAttack.shn",
}};

constexpr std::array<std::uint32_t, 64> kMd5Shift{{
    7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
    5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
    4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
    6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21,
}};

constexpr std::array<std::uint32_t, 64> kMd5K{{
    0xd76aa478U, 0xe8c7b756U, 0x242070dbU, 0xc1bdceeeU,
    0xf57c0fafU, 0x4787c62aU, 0xa8304613U, 0xfd469501U,
    0x698098d8U, 0x8b44f7afU, 0xffff5bb1U, 0x895cd7beU,
    0x6b901122U, 0xfd987193U, 0xa679438eU, 0x49b40821U,
    0xf61e2562U, 0xc040b340U, 0x265e5a51U, 0xe9b6c7aaU,
    0xd62f105dU, 0x02441453U, 0xd8a1e681U, 0xe7d3fbc8U,
    0x21e1cde6U, 0xc33707d6U, 0xf4d50d87U, 0x455a14edU,
    0xa9e3e905U, 0xfcefa3f8U, 0x676f02d9U, 0x8d2a4c8aU,
    0xfffa3942U, 0x8771f681U, 0x6d9d6122U, 0xfde5380cU,
    0xa4beea44U, 0x4bdecfa9U, 0xf6bb4b60U, 0xbebfbc70U,
    0x289b7ec6U, 0xeaa127faU, 0xd4ef3085U, 0x04881d05U,
    0xd9d4d039U, 0xe6db99e5U, 0x1fa27cf8U, 0xc4ac5665U,
    0xf4292244U, 0x432aff97U, 0xab9423a7U, 0xfc93a039U,
    0x655b59c3U, 0x8f0ccc92U, 0xffeff47dU, 0x85845dd1U,
    0x6fa87e4fU, 0xfe2ce6e0U, 0xa3014314U, 0x4e0811a1U,
    0xf7537e82U, 0xbd3af235U, 0x2ad7d2bbU, 0xeb86d391U,
}};

std::uint32_t ReadU32LE(const Byte* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

void WriteU32LE(Byte* p, std::uint32_t value) noexcept {
    p[0] = static_cast<Byte>(value & 0xFFU);
    p[1] = static_cast<Byte>((value >> 8U) & 0xFFU);
    p[2] = static_cast<Byte>((value >> 16U) & 0xFFU);
    p[3] = static_cast<Byte>((value >> 24U) & 0xFFU);
}

bool LoadFile(const std::filesystem::path& path, ByteVector& bytes) {
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    if (!stream) return false;

    const auto end = stream.tellg();
    if (end < 0) return false;
    bytes.resize(static_cast<std::size_t>(end));
    stream.seekg(0, std::ios::beg);
    if (!bytes.empty()) {
        stream.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
    }
    return stream.good() || stream.eof();
}

void DecodeShnBody(Byte* data, std::size_t size) noexcept {
    if (!data || size == 0) return;

    Byte key = static_cast<Byte>(size);
    for (std::size_t k = size; k > 0; --k) {
        const std::size_t i = k - 1;
        data[i] ^= key;

        Byte next = static_cast<Byte>((i & 0x0FU) + 0x55U);
        next ^= static_cast<Byte>(i * 11U);
        next ^= key;
        next ^= 0xAAU;
        key = next;
    }
}

std::array<Byte, 16> Md5(ByteVector message) {
    const std::uint64_t originalBits = static_cast<std::uint64_t>(message.size()) * 8ULL;
    message.push_back(0x80U);
    while ((message.size() % 64U) != 56U) {
        message.push_back(0);
    }
    for (unsigned shift = 0; shift < 64; shift += 8) {
        message.push_back(static_cast<Byte>((originalBits >> shift) & 0xFFULL));
    }

    std::uint32_t a0 = 0x67452301U;
    std::uint32_t b0 = 0xefcdab89U;
    std::uint32_t c0 = 0x98badcfeU;
    std::uint32_t d0 = 0x10325476U;

    for (std::size_t offset = 0; offset < message.size(); offset += 64U) {
        std::array<std::uint32_t, 16> words{};
        for (std::size_t i = 0; i < words.size(); ++i) {
            words[i] = ReadU32LE(message.data() + offset + i * 4U);
        }

        std::uint32_t a = a0;
        std::uint32_t b = b0;
        std::uint32_t c = c0;
        std::uint32_t d = d0;

        for (std::uint32_t i = 0; i < 64U; ++i) {
            std::uint32_t f = 0;
            std::uint32_t g = 0;
            if (i < 16U) {
                f = (b & c) | ((~b) & d);
                g = i;
            } else if (i < 32U) {
                f = (d & b) | ((~d) & c);
                g = (5U * i + 1U) & 0x0FU;
            } else if (i < 48U) {
                f = b ^ c ^ d;
                g = (3U * i + 5U) & 0x0FU;
            } else {
                f = c ^ (b | (~d));
                g = (7U * i) & 0x0FU;
            }

            const std::uint32_t rotated = std::rotl(
                static_cast<std::uint32_t>(a + f + kMd5K[i] + words[g]),
                static_cast<int>(kMd5Shift[i]));
            a = d;
            d = c;
            c = b;
            b = static_cast<std::uint32_t>(b + rotated);
        }

        a0 = static_cast<std::uint32_t>(a0 + a);
        b0 = static_cast<std::uint32_t>(b0 + b);
        c0 = static_cast<std::uint32_t>(c0 + c);
        d0 = static_cast<std::uint32_t>(d0 + d);
    }

    std::array<Byte, 16> digest{};
    WriteU32LE(digest.data() + 0, a0);
    WriteU32LE(digest.data() + 4, b0);
    WriteU32LE(digest.data() + 8, c0);
    WriteU32LE(digest.data() + 12, d0);
    return digest;
}

std::array<Byte, 32> Md5Hex(const ByteVector& bytes) {
    static constexpr char kHex[] = "0123456789abcdef";
    const auto digest = Md5(bytes);
    std::array<Byte, 32> text{};
    for (std::size_t i = 0; i < digest.size(); ++i) {
        text[i * 2U] = static_cast<Byte>(kHex[digest[i] >> 4U]);
        text[i * 2U + 1U] = static_cast<Byte>(kHex[digest[i] & 0x0FU]);
    }
    return text;
}

Shine::Result<std::array<Byte, 32>> DecodeAndHash(
    const std::filesystem::path& path,
    const char* fileName) {
    ByteVector bytes;
    if (!LoadFile(path, bytes)) {
        return Shine::Result<std::array<Byte, 32>>::Failure(
            "failed to read TW2012 protected SHN " + std::string(fileName));
    }
    if (bytes.size() < 0x24U) {
        return Shine::Result<std::array<Byte, 32>>::Failure(
            "TW2012 protected SHN is shorter than 0x24 bytes: " + std::string(fileName));
    }

    const std::uint32_t declaredSize = ReadU32LE(bytes.data() + 0x20U);
    if (declaredSize < 0x24U || declaredSize > bytes.size()) {
        return Shine::Result<std::array<Byte, 32>>::Failure(
            "TW2012 protected SHN has invalid declared size: " + std::string(fileName));
    }

    bytes.resize(declaredSize);
    DecodeShnBody(bytes.data() + 0x24U, bytes.size() - 0x24U);
    return Shine::Result<std::array<Byte, 32>>::Success(Md5Hex(bytes));
}

} // namespace

Shine::Result<Shine::ByteVector> BuildTw2012ShnChecksumBlock(
    const std::filesystem::path& dataRoot) {
    std::error_code ec;
    if (dataRoot.empty() || !std::filesystem::is_directory(dataRoot, ec) || ec) {
        return Shine::Result<Shine::ByteVector>::Failure(
            "TW2012 data root is not a readable directory");
    }

    Shine::ByteVector checksum;
    checksum.reserve(kProtectedFiles.size() * 32U);
    for (const char* fileName : kProtectedFiles) {
        const auto digest = DecodeAndHash(dataRoot / fileName, fileName);
        if (!digest.ok()) {
            return Shine::Result<Shine::ByteVector>::Failure(digest.error());
        }
        checksum.insert(checksum.end(), digest.value().begin(), digest.value().end());
    }

    return Shine::Result<Shine::ByteVector>::Success(std::move(checksum));
}
