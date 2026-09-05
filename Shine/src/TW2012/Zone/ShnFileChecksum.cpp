#include "TW2012/Zone/ShnFileChecksum.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>

namespace Shine::TW2012::Zone {
namespace {

constexpr std::array<std::string_view, kCheckedShnFileCount> kFiles{
    "AbState.shn",
    "ActiveSkill.shn",
    "CharacterTitleData.shn",
    "ChargedEffect.shn",
    "ClassName.shn",
    "Gather.shn",
    "GradeItemOption.shn",
    "ItemDismantle.shn",
    "ItemInfo.shn",
    "MapInfo.shn",
    "MiniHouse.shn",
    "MiniHouseFurniture.shn",
    "MiniHouseObjAni.shn",
    "MobInfo.shn",
    "PassiveSkill.shn",
    "Riding.shn",
    "SubAbState.shn",
    "UpgradeInfo.shn",
    "WeaponAttrib.shn",
    "WeaponTitleData.shn",
    "MiniHouseFurnitureObjEffect.shn",
    "MiniHouseEndure.shn",
    "DiceDividind.shn",
    "ActionViewInfo.shn",
    "AuctionCost.shn",
    "AuctionLimit.shn",
    "AuctionPeriod.shn",
    "MapLinkPoint.shn",
    "MapWayPoint.shn",
    "PVPNoAttack.shn",
};

std::uint32_t ReadU32(ByteView input, std::size_t offset) {
    return static_cast<std::uint32_t>(input[offset]) |
        (static_cast<std::uint32_t>(input[offset + 1]) << 8U) |
        (static_cast<std::uint32_t>(input[offset + 2]) << 16U) |
        (static_cast<std::uint32_t>(input[offset + 3]) << 24U);
}

void CryptShnBody(MutableByteView body) {
    if (body.empty()) return;
    Byte key = static_cast<Byte>(body.size());
    for (std::size_t k = body.size(); k > 0; --k) {
        const std::size_t i = k - 1;
        body[i] = static_cast<Byte>(body[i] ^ key);
        Byte next = static_cast<Byte>(static_cast<Byte>(i) & 0x0FU);
        next = static_cast<Byte>(next + 0x55U);
        next = static_cast<Byte>(next ^ static_cast<Byte>(static_cast<Byte>(i) * 11U));
        next = static_cast<Byte>(next ^ key);
        next = static_cast<Byte>(next ^ 0xAAU);
        key = next;
    }
}

constexpr std::uint32_t RotateLeft(std::uint32_t value, std::uint32_t shift) {
    return (value << shift) | (value >> (32U - shift));
}

class Md5 {
public:
    Md5() = default;

    void Update(ByteView input) {
        bitCount_ += static_cast<std::uint64_t>(input.size()) * 8ULL;
        std::size_t offset = 0;

        if (bufferSize_ != 0) {
            const auto needed = 64U - bufferSize_;
            const auto take = std::min<std::size_t>(needed, input.size());
            std::memcpy(buffer_.data() + bufferSize_, input.data(), take);
            bufferSize_ += take;
            offset += take;
            if (bufferSize_ == 64U) {
                Transform(buffer_.data());
                bufferSize_ = 0;
            }
        }

        while (offset + 64U <= input.size()) {
            Transform(input.data() + offset);
            offset += 64U;
        }

        if (offset < input.size()) {
            bufferSize_ = input.size() - offset;
            std::memcpy(buffer_.data(), input.data() + offset, bufferSize_);
        }
    }

    std::array<Byte, 16> Finalize() {
        const std::uint64_t originalBits = bitCount_;
        std::array<Byte, 64> padding{};
        padding[0] = 0x80;
        const auto padLength = bufferSize_ < 56U ? 56U - bufferSize_ : 120U - bufferSize_;
        Update(ByteView(padding.data(), padLength));

        std::array<Byte, 8> lengthBytes{};
        for (std::size_t i = 0; i < lengthBytes.size(); ++i) {
            lengthBytes[i] = static_cast<Byte>((originalBits >> (8U * i)) & 0xFFU);
        }
        Update(lengthBytes);

        std::array<Byte, 16> digest{};
        for (std::size_t i = 0; i < state_.size(); ++i) {
            digest[i * 4 + 0] = static_cast<Byte>(state_[i] & 0xFFU);
            digest[i * 4 + 1] = static_cast<Byte>((state_[i] >> 8U) & 0xFFU);
            digest[i * 4 + 2] = static_cast<Byte>((state_[i] >> 16U) & 0xFFU);
            digest[i * 4 + 3] = static_cast<Byte>((state_[i] >> 24U) & 0xFFU);
        }
        return digest;
    }

private:
    void Transform(const Byte* block) {
        static constexpr std::array<std::uint32_t, 64> shifts{
            7,12,17,22, 7,12,17,22, 7,12,17,22, 7,12,17,22,
            5,9,14,20, 5,9,14,20, 5,9,14,20, 5,9,14,20,
            4,11,16,23, 4,11,16,23, 4,11,16,23, 4,11,16,23,
            6,10,15,21, 6,10,15,21, 6,10,15,21, 6,10,15,21,
        };
        static constexpr std::array<std::uint32_t, 64> constants{
            0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
            0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
            0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
            0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
            0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
            0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
            0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
            0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391,
        };

        std::array<std::uint32_t, 16> words{};
        for (std::size_t i = 0; i < words.size(); ++i) {
            const auto base = i * 4;
            words[i] = static_cast<std::uint32_t>(block[base]) |
                (static_cast<std::uint32_t>(block[base + 1]) << 8U) |
                (static_cast<std::uint32_t>(block[base + 2]) << 16U) |
                (static_cast<std::uint32_t>(block[base + 3]) << 24U);
        }

        auto a = state_[0];
        auto b = state_[1];
        auto c = state_[2];
        auto d = state_[3];

        for (std::uint32_t i = 0; i < 64U; ++i) {
            std::uint32_t f = 0;
            std::uint32_t g = 0;
            if (i < 16U) {
                f = (b & c) | ((~b) & d);
                g = i;
            } else if (i < 32U) {
                f = (d & b) | ((~d) & c);
                g = (5U * i + 1U) % 16U;
            } else if (i < 48U) {
                f = b ^ c ^ d;
                g = (3U * i + 5U) % 16U;
            } else {
                f = c ^ (b | (~d));
                g = (7U * i) % 16U;
            }

            const auto previousD = d;
            d = c;
            c = b;
            b = b + RotateLeft(a + f + constants[i] + words[g], shifts[i]);
            a = previousD;
        }

        state_[0] += a;
        state_[1] += b;
        state_[2] += c;
        state_[3] += d;
    }

    std::array<std::uint32_t, 4> state_{0x67452301U, 0xefcdab89U, 0x98badcfeU, 0x10325476U};
    std::uint64_t bitCount_{};
    std::array<Byte, 64> buffer_{};
    std::size_t bufferSize_{};
};

std::string Md5Hex(ByteView bytes) {
    Md5 md5;
    md5.Update(bytes);
    const auto digest = md5.Finalize();
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (const auto byte : digest) out << std::setw(2) << static_cast<unsigned>(byte);
    return out.str();
}

bool IsLowerHex(Byte value) {
    return (value >= static_cast<Byte>('0') && value <= static_cast<Byte>('9')) ||
        (value >= static_cast<Byte>('a') && value <= static_cast<Byte>('f'));
}

}

const std::array<std::string_view, kCheckedShnFileCount>& CheckedShnFileNames() {
    return kFiles;
}

Result<std::string> ComputeShnFileChecksum(ByteView encryptedFile) {
    if (encryptedFile.size() < 0x24U) {
        return Result<std::string>::Failure("SHN file is smaller than the 0x24-byte header");
    }

    const auto total = static_cast<std::size_t>(ReadU32(encryptedFile, 0x20U));
    if (total < 0x24U || total > encryptedFile.size()) {
        return Result<std::string>::Failure("SHN total length at 0x20 is outside the file");
    }

    ByteVector decoded(encryptedFile.begin(), encryptedFile.begin() + static_cast<std::ptrdiff_t>(total));
    CryptShnBody(MutableByteView(decoded.data() + 0x24U, total - 0x24U));
    return Result<std::string>::Success(Md5Hex(decoded));
}

Result<std::string> ComputeShnFileChecksum(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        return Result<std::string>::Failure("cannot open SHN file: " + path.string());
    }
    const auto size = input.tellg();
    if (size < 0) {
        return Result<std::string>::Failure("cannot determine SHN file size: " + path.string());
    }
    input.seekg(0, std::ios::beg);
    ByteVector bytes(static_cast<std::size_t>(size));
    if (!bytes.empty()) {
        input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!input) {
            return Result<std::string>::Failure("cannot read complete SHN file: " + path.string());
        }
    }
    auto result = ComputeShnFileChecksum(bytes);
    if (!result.ok()) {
        return Result<std::string>::Failure(path.string() + ": " + result.error());
    }
    return result;
}

Result<ShnChecksumValidation> ValidateShnFileChecksums(
    const std::filesystem::path& root,
    ByteView clientChecksumBlock) {
    if (clientChecksumBlock.size() != kShnChecksumBlockSize) {
        return Result<ShnChecksumValidation>::Failure("TW2012 MAP_LOGIN checksum block must be exactly 960 bytes");
    }
    for (const auto byte : clientChecksumBlock) {
        if (!IsLowerHex(byte)) {
            return Result<ShnChecksumValidation>::Failure("TW2012 MAP_LOGIN checksum block contains non-lowercase-hex data");
        }
    }

    for (std::size_t index = 0; index < kFiles.size(); ++index) {
        const auto begin = clientChecksumBlock.begin() + static_cast<std::ptrdiff_t>(index * kShnChecksumHexSize);
        const std::string expected(begin, begin + static_cast<std::ptrdiff_t>(kShnChecksumHexSize));
        const auto path = root / std::string(kFiles[index]);
        auto actual = ComputeShnFileChecksum(path);
        if (!actual.ok()) {
            return Result<ShnChecksumValidation>::Failure(
                "TW2012 SHN check failed index=" + std::to_string(index) +
                " file=" + std::string(kFiles[index]) + ": " + actual.error());
        }
        if (actual.value() != expected) {
            ShnChecksumValidation result;
            result.mismatch = ShnChecksumMismatch{
                .index = index,
                .fileName = std::string(kFiles[index]),
                .expectedClientHash = expected,
                .serverHash = actual.value(),
            };
            return Result<ShnChecksumValidation>::Success(std::move(result));
        }
    }

    return Result<ShnChecksumValidation>::Success(ShnChecksumValidation{});
}

}
