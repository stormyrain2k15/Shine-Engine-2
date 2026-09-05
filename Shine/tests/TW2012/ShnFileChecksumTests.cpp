#include "TestSupport.h"
#include "TW2012/Zone/ShnFileChecksum.h"

#include <filesystem>
#include <fstream>
#include <string>

int main() {
    using namespace Shine;
    using namespace Shine::TW2012::Zone;

    const auto& names = CheckedShnFileNames();
    CHECK(names.size() == 30);
    CHECK(names.front() == "AbState.shn");
    CHECK(names.back() == "PVPNoAttack.shn");

    const ByteVector encryptedFixture{
        0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
        0x08,0x09,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,
        0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,
        0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F,
        0x35,0x00,0x00,0x00,
        0xA0,0x54,0xBE,0x6A,0xB4,0x70,0xC2,0x76,
        0xD8,0x4C,0xD6,0x62,0x2C,0x68,0x3A,0x4E,0x00,
    };

    auto hash = ComputeShnFileChecksum(encryptedFixture);
    CHECK(hash.ok());
    if (hash.ok()) CHECK(hash.value() == "7172c2b02acad657e7e9ef8a260da6a5");

    CHECK(!ComputeShnFileChecksum(ByteVector(35, 0)).ok());

    const auto root = std::filesystem::temp_directory_path() / "shine-tw2012-shn-check";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    for (const auto name : names) {
        std::ofstream out(root / std::string(name), std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(encryptedFixture.data()),
                  static_cast<std::streamsize>(encryptedFixture.size()));
    }

    std::string expected;
    for (std::size_t i = 0; i < names.size(); ++i) {
        expected += "7172c2b02acad657e7e9ef8a260da6a5";
    }
    ByteVector checksum(expected.begin(), expected.end());
    auto valid = ValidateShnFileChecksums(root, checksum);
    CHECK(valid.ok());
    if (valid.ok()) CHECK(!valid.value().mismatch.has_value());

    checksum[2 * 32] = static_cast<Byte>('0');
    if (checksum[2 * 32] == static_cast<Byte>('7')) checksum[2 * 32] = static_cast<Byte>('8');
    auto mismatch = ValidateShnFileChecksums(root, checksum);
    CHECK(mismatch.ok());
    if (mismatch.ok()) {
        CHECK(mismatch.value().mismatch.has_value());
        if (mismatch.value().mismatch) {
            CHECK(mismatch.value().mismatch->index == 2);
            CHECK(mismatch.value().mismatch->fileName == "CharacterTitleData.shn");
            CHECK(mismatch.value().mismatch->serverHash == "7172c2b02acad657e7e9ef8a260da6a5");
        }
    }

    CHECK(!ValidateShnFileChecksums(root, ByteVector(959, static_cast<Byte>('0'))).ok());
    std::filesystem::remove(root / "AbState.shn");
    CHECK(!ValidateShnFileChecksums(root, ByteVector(expected.begin(), expected.end())).ok());

    std::filesystem::remove_all(root);
    return FinishTests("TW2012ShnFileChecksumTests");
}
