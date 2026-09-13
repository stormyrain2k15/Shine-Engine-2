#include "live/tw2012shnchecksum.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

using Shine::Byte;
using Shine::ByteVector;

#define CHECK(expr)                                                                            \
    do {                                                                                       \
        if (!(expr)) {                                                                         \
            std::cerr << "CHECK failed: " #expr " at " << __FILE__ << ':' << __LINE__ << '\n'; \
            std::exit(1);                                                                      \
        }                                                                                      \
    } while (false)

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

constexpr std::array<const char*, 30> kExpectedMd5{{
    "b47c45b624d100755dd582b922dd1408",
    "1d96fbcebcf7f7f73cce8f40fbda1bfe",
    "55bf9ae8713f86a5b107fad93e958320",
    "0a84d249206e8730ea9478446b96a9de",
    "69c9ad318e004d0cad5de669f2e64a28",
    "4aee332e461275a5bbad8e4dbdbfc91a",
    "81690b5fd7b9898151b8183e3516a58d",
    "0564bf1b02c5a00ac65c7847d4113248",
    "429a718ff9e58b42318340034f128df7",
    "6291552e08c9b4806ee481d829cd90da",
    "06aa2536f6c3c19c838797dbe70219e4",
    "b5ccd7fe5b7c5d856d8896213ad534ec",
    "7f60d14e8360555c339b6d3723627998",
    "09f799e0f57a4f0accddddb67a173e73",
    "2589b45c25bac3ce0bfce65cfd36db98",
    "32bc72baaca8066c72f97b71816811ec",
    "fdbcbbbd04cbcb76dbce825fd77e216d",
    "5019a366a6bb428765fac4a14079f1f7",
    "f94994e1fe290c3053e0f866f84d5474",
    "2455de4cd6d7ae03e8d18edddee13ce4",
    "71cd0bcd3bf46232ed93e76d63275bad",
    "4555c8e1d966b67ee9dacf647013b1d6",
    "db842c32a40d5874cfa8cfeb4cb0b461",
    "c16077f52e70e2a93ff13d77e150589a",
    "041c76598ea035e34eab5b8f6ea96f35",
    "d6413d3c9e88c2437de2a3bd3c8550c9",
    "18ca5ddf49aa70a5e8f6d08644b5a896",
    "f8cabc1fa7fcb8bd602d792d7d1d8494",
    "733fc8bcc72838495589096bec99b5af",
    "210165539223c15908562a223cab447f",
}};

void EncodeShnBody(ByteVector& file) {
    CHECK(file.size() >= 0x24);
    const std::size_t bodySize = file.size() - 0x24;
    Byte key = static_cast<Byte>(bodySize);
    for (std::size_t k = bodySize; k > 0; --k) {
        const std::size_t i = k - 1;
        file[0x24 + i] ^= key;
        Byte next = static_cast<Byte>((i & 0x0FU) + 0x55U);
        next ^= static_cast<Byte>(i * 11U);
        next ^= key;
        next ^= 0xAAU;
        key = next;
    }
}

ByteVector MakeEncodedFixture(std::size_t index) {
    ByteVector decoded(0x30, 0);
    for (std::size_t i = 0; i < 0x20; ++i) {
        decoded[i] = static_cast<Byte>((index + i * 3U) & 0xFFU);
    }

    const std::uint32_t declaredSize = static_cast<std::uint32_t>(decoded.size());
    decoded[0x20] = static_cast<Byte>(declaredSize & 0xFFU);
    decoded[0x21] = static_cast<Byte>((declaredSize >> 8U) & 0xFFU);
    decoded[0x22] = static_cast<Byte>((declaredSize >> 16U) & 0xFFU);
    decoded[0x23] = static_cast<Byte>((declaredSize >> 24U) & 0xFFU);

    for (std::size_t i = 0x24; i < decoded.size(); ++i) {
        decoded[i] = static_cast<Byte>((index * 7U + i) & 0xFFU);
    }

    EncodeShnBody(decoded);
    return decoded;
}

void WriteFile(const std::filesystem::path& path, const ByteVector& bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    CHECK(out.good());
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    CHECK(out.good());
}

std::filesystem::path PrepareFixtureDirectory() {
    const auto root = std::filesystem::temp_directory_path() / "shine_tw2012_checksum_test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    CHECK(std::filesystem::create_directories(root));

    for (std::size_t i = 0; i < kProtectedFiles.size(); ++i) {
        WriteFile(root / kProtectedFiles[i], MakeEncodedFixture(i));
    }
    return root;
}

void TestBuildsExactRetailOrderedChecksumBlock() {
    const auto root = PrepareFixtureDirectory();
    const auto result = BuildTw2012ShnChecksumBlock(root);
    CHECK(result.ok());
    CHECK(result.value().size() == 960);

    for (std::size_t i = 0; i < kExpectedMd5.size(); ++i) {
        const auto offset = i * 32U;
        const std::string actual(
            reinterpret_cast<const char*>(result.value().data() + offset),
            32);
        CHECK(actual == kExpectedMd5[i]);
    }

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}

void TestMissingProtectedFileFailsWithFileName() {
    const auto root = PrepareFixtureDirectory();
    CHECK(std::filesystem::remove(root / "PVPNoAttack.shn"));

    const auto result = BuildTw2012ShnChecksumBlock(root);
    CHECK(!result.ok());
    CHECK(result.error().find("PVPNoAttack.shn") != std::string::npos);

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}

} // namespace

int main() {
    TestBuildsExactRetailOrderedChecksumBlock();
    TestMissingProtectedFileFailsWithFileName();
    std::cout << "TW2012_SHN_CHECKSUM_TESTS=PASS\n";
    return 0;
}
