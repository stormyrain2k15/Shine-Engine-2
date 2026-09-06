#include "TestSupport.h"
#include "TW2012/Zone/MidMapCatalog.h"

#include <filesystem>
#include <fstream>
#include <string>

using namespace Shine;
using namespace Shine::Protocol::TW2012;
using Shine::TW2012::Zone::LoadMidMapCatalog;

namespace {
std::string FixedText(const auto& bytes) {
    std::string out;
    for (const auto byte : bytes) {
        if (byte == 0) break;
        out.push_back(static_cast<char>(byte));
    }
    return out;
}
}

int main() {
    const auto path = std::filesystem::temp_directory_path() / "shine_tw2012_mid_field_test.txt";
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << "#Table\tFieldList\r\n"
            << "#ColumnType\tString[13]\tString[4]\tString[4]\tBYTE\tBYTE\tBYTE\r\n"
            << "#ColumnName\tMapIDClient\tSubFrom\tSubTo\tSerial\tFiesta\tHero\r\n"
            << "#Record\tRou\t-\t-\t0\t0\t0\r\n"
            << "#Record\tMI_HBat2\t0\t4\t120\t3\t3\r\n"
            << "#Record\tMI_R_Slime\t0\t4\t116\t1\t1\r\n"
            << "#Record\tMI_Tower01\t0\t4\t131\t3\t3\r\n"
            << "#Table\tGuildTournamentMap\r\n"
            << "#ColumnName\tMapIDClient\tGTMapNo\r\n"
            << "#Record\tGuildT04\t0\r\n";
    }

    auto catalog = LoadMidMapCatalog(path, "Fiesta");
    CHECK(catalog.ok());
    if (catalog.ok()) {
        CHECK(catalog.value().size() == 3);
        if (catalog.value().size() == 3) {
            CHECK(MidName3Text(catalog.value()[0].mapName) == "MI_HBat2");
            CHECK(FixedText(catalog.value()[0].subFrom) == "0");
            CHECK(FixedText(catalog.value()[0].subTo) == "4");
            CHECK(catalog.value()[0].zoneNo == 3);

            CHECK(MidName3Text(catalog.value()[1].mapName) == "MI_R_Slime");
            CHECK(catalog.value()[1].zoneNo == 1);

            CHECK(MidName3Text(catalog.value()[2].mapName) == "MI_Tower01");
            CHECK(catalog.value()[2].zoneNo == 3);
        }
    }

    auto hero = LoadMidMapCatalog(path, "Hero");
    CHECK(hero.ok());
    CHECK(hero.ok() && hero.value().size() == 3);

    auto missingNation = LoadMidMapCatalog(path, "MissingNation");
    CHECK(!missingNation.ok());

    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    return FinishTests("TW2012MidMapCatalogTests");
}
