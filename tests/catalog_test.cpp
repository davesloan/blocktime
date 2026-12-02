// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <filesystem>
#include <fstream>
#include <map>
#include <string>

#include <gtest/gtest.h>

#include "catalog.h"

using namespace blocktime;
namespace fs = std::filesystem;

namespace {

const std::string kFreighter = R"(code: 777F
family: "777"
role: freighter
turnaround_min: 60
max_range_nm: 4900
ground_min: { catering: 5, refuelling: 8, boarding: 20, deboarding: 10 }
cruise_speed_kt: 490
lease_per_block_hour: 5195
sim_folder: PMDG 777F
wingspan_m: 64.8
simbrief_base_types: [B77L]
factory: KPAE
layouts:
  - name: 777F Freighter
    holds:
      - { hold: main_deck, share_lb: 180000, ratio: 40 }
)";

const std::string k738 = R"(code: 737-800
family: "737"
role: airliner
turnaround_min: 35
max_range_nm: 2900
ground_min: { catering: 5, refuelling: 5, boarding: 10, deboarding: 8 }
cruise_speed_kt: 450
lease_per_block_hour: 940
sim_folder: PMDG 737-800
wingspan_m: 35.8
simbrief_base_types: [B738]
factory: KBFI
layouts:
  - name: 737-800 Two-class
    cabins: { business: 16, economy: 144 }
    holds:
      - { hold: forward, share_lb: 7500, ratio: 4 }
      - { hold: aft, share_lb: 9500, ratio: 5 }
  - name: 737-800 All-economy
    cabins: { economy: 184 }
    holds:
      - { hold: forward, share_lb: 7500, ratio: 4 }
      - { hold: aft, share_lb: 9500, ratio: 5 }
)";

std::string parseError(const std::string& yaml) {
    std::string error;
    EXPECT_FALSE(parseAircraftFile(yaml, "test.yaml", &error).has_value());
    return error;
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
    text.replace(text.find(from), from.size(), to);
    return text;
}

}  // namespace

TEST(AircraftFiles, ShippedFilesAllLoad) {
    std::vector<std::string> notices;
    const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", &notices);
    EXPECT_TRUE(notices.empty()) << (notices.empty() ? "" : notices[0]);
    ASSERT_EQ(catalog.types.size(), 6u);
    EXPECT_EQ(catalog.type("737-800")->simFolder, "PMDG 737-800");
    EXPECT_EQ(catalog.type("737-800 BBJ2")->simFolder, "PMDG 737-800BBJ2");
    EXPECT_EQ(catalog.type("737-800 BCF")->simFolder, "PMDG 737-800BCF");
    EXPECT_EQ(catalog.type("777-200ER")->simFolder, "PMDG 777-200ER");
    EXPECT_EQ(catalog.type("777-300ER")->simFolder, "PMDG 777-300ER");
    EXPECT_EQ(catalog.type("777F")->simFolder, "PMDG 777F");
    EXPECT_EQ(catalog.airframes.size(), 7u);

    // N814SX's SimBrief airframe (docs/notes/simbrief-airframes.md): base type BBJ2, 48 seats, 17,645 lb split 4:5.
    const CatalogType* bbj = catalog.type("737-800 BBJ2");
    EXPECT_EQ(bbj->simbriefBaseTypes, std::vector<std::string>{"BBJ2"});
    EXPECT_EQ(bbj->hourlyLeaseCents, 60'000);
    const CatalogAirframe* vip = catalog.airframe("737-800 BBJ2 VIP");
    ASSERT_NE(vip, nullptr);
    EXPECT_EQ(vip->cabins[0].seats, 48);
    EXPECT_EQ(vip->holds[0].maxLb, 7842);
    EXPECT_EQ(vip->holds[1].maxLb, 9803);
    EXPECT_EQ(catalog.type("777-300ER")->factoryIcao, "KPAE");
}

TEST(AircraftFiles, ParsesTypeAndLayouts) {
    std::string error;
    const auto catalog = parseAircraftFile(k738, "pmdg-737-800.yaml", &error);
    ASSERT_TRUE(catalog.has_value()) << error;
    ASSERT_EQ(catalog->types.size(), 1u);
    const CatalogType& t = catalog->types[0];
    EXPECT_EQ(t.simbriefBaseTypes, std::vector<std::string>{"B738"});
    EXPECT_EQ(t.factoryIcao, "KBFI");
    EXPECT_EQ(t.turnaroundMin, 35);
    EXPECT_DOUBLE_EQ(t.wingspanM, 35.8);
    ASSERT_EQ(catalog->airframes.size(), 2u);
    const CatalogAirframe& two = catalog->airframes[0];
    EXPECT_EQ(two.name, "737-800 Two-class");
    EXPECT_EQ(two.typeCode, "737-800");
    ASSERT_EQ(two.holds.size(), 2u);
    EXPECT_EQ(two.holds[0].hold, "forward");
    EXPECT_EQ(two.holds[0].maxLb, 7500);
    EXPECT_EQ(two.holds[0].ratio, 4);
    EXPECT_EQ(two.holds[1].hold, "aft");
    EXPECT_EQ(two.holds[1].maxLb, 9500);
    EXPECT_EQ(two.holds[1].ratio, 5);
}

TEST(AircraftFiles, BadFileIsSkippedWithNotice) {
    const fs::path dir = fs::temp_directory_path() / "blocktime-aircraft-files-test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "good.yaml") << k738;
    std::ofstream(dir / "bad.yaml") << "code: [not closed\n";
    std::vector<std::string> notices;
    const Catalog catalog = loadCatalogDir(dir, &notices);
    EXPECT_EQ(catalog.types.size(), 1u);
    ASSERT_EQ(notices.size(), 1u);
    EXPECT_NE(notices[0].find("bad.yaml"), std::string::npos) << notices[0];
    fs::remove_all(dir);
}

TEST(AircraftFiles, AcceptsAFreighterWithHoldsOnly) {
    std::string error;
    const auto catalog = parseAircraftFile(kFreighter, "f.yaml", &error);
    ASSERT_TRUE(catalog.has_value()) << error;
    EXPECT_TRUE(catalog->airframes[0].cabins.empty());
}

TEST(AircraftFiles, RejectsCabinsOnAFreighter) {
    const std::string error = parseError(replaced(kFreighter, "    holds:", "    cabins: { economy: 10 }\n    holds:"));
    EXPECT_NE(error.find("freighter"), std::string::npos) << error;
    EXPECT_EQ(error.rfind("test.yaml line ", 0), 0u) << error;
}

TEST(AircraftFiles, RejectsLeaseNotMultipleOfFive) {
    EXPECT_NE(parseError(replaced(kFreighter, "lease_per_block_hour: 5195", "lease_per_block_hour: 5196"))
                  .find("multiple of 5"),
              std::string::npos);
}

TEST(AircraftFiles, RejectsBadRoleAndDuplicateHold) {
    EXPECT_NE(parseError(replaced(kFreighter, "role: freighter", "role: bomber")).find("role"), std::string::npos);
    const std::string twice = replaced(kFreighter, "      - { hold: main_deck, share_lb: 180000, ratio: 40 }",
                                       "      - { hold: forward, share_lb: 1000, ratio: 1 }\n"
                                       "      - { hold: forward, share_lb: 1000, ratio: 1 }");
    EXPECT_NE(parseError(twice).find("forward"), std::string::npos);
}

TEST(AircraftFiles, RequiresSimFolderBaseTypesAndFactory) {
    EXPECT_NE(parseError(replaced(kFreighter, "sim_folder: PMDG 777F\n", "")).find("sim_folder"), std::string::npos);
    EXPECT_NE(parseError(replaced(kFreighter, "simbrief_base_types: [B77L]\n", "")).find("simbrief_base_types"),
              std::string::npos);
    EXPECT_NE(parseError(replaced(kFreighter, "factory: KPAE\n", "")).find("factory"), std::string::npos);
}

// D-269: Dave's 777-300ER layout, three classes, 370 seats (SimBrief's max passengers).
TEST(AircraftFiles, Shipped777300erHasThreeClasses) {
    const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    const CatalogAirframe* standard = catalog.airframe("777-300ER Standard");
    ASSERT_NE(standard, nullptr);
    std::map<std::string, int> seats;
    int total = 0;
    for (const auto& c : standard->cabins) {
        seats[c.cabinClass] = c.seats;
        total += c.seats;
    }
    EXPECT_EQ(seats["first"], 12);
    EXPECT_EQ(seats["business"], 42);
    EXPECT_EQ(seats["economy"], 316);
    EXPECT_EQ(total, 370);
}

TEST(AircraftFiles, Shipped737800LayoutsArePremiumAndEconomy) {  // D-302, D-304
    const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    EXPECT_NE(catalog.airframe("737-800 Economy"), nullptr);
    EXPECT_EQ(catalog.airframe("737-800 Two-class"), nullptr);
    EXPECT_EQ(catalog.airframe("737-800 All-economy"), nullptr);
    const CatalogAirframe* two = catalog.airframe("737-800 Premium");
    ASSERT_NE(two, nullptr);
    std::map<std::string, int> seats;
    for (const auto& c : two->cabins) seats[c.cabinClass] = c.seats;
    EXPECT_EQ(seats, (std::map<std::string, int>{{"first", 12}, {"economy", 148}}));
    ASSERT_EQ(two->holds.size(), 2u);
    EXPECT_EQ(two->holds[0].hold, "forward");
    EXPECT_EQ(two->holds[0].maxLb, 7846);
    EXPECT_EQ(two->holds[1].hold, "aft");
    EXPECT_EQ(two->holds[1].maxLb, 9799);
}

TEST(Catalog, HourlyLeaseFromFile) {  // D-284
    std::vector<std::string> notices;
    const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", &notices);
    ASSERT_NE(catalog.type("737-800"), nullptr);
    ASSERT_NE(catalog.type("777F"), nullptr);
    EXPECT_EQ(catalog.type("737-800")->hourlyLeaseCents, 94000);
    EXPECT_EQ(catalog.type("777F")->hourlyLeaseCents, 519500);
}

TEST(AircraftFiles, No737600) {  // D-304
    const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    EXPECT_EQ(catalog.type("737-600"), nullptr);
    for (const CatalogAirframe& a : catalog.airframes) EXPECT_NE(a.typeCode, "737-600") << a.name;
}

// D-307, D-308: the range fully loaded (a warning in New Journey) and the GSX fallback minutes (journey gaps).
TEST(Catalog, ReadsRangeAndGroundMinutes) {
    std::string error;
    const auto catalog = parseAircraftFile(k738, "test.yaml", &error);
    ASSERT_TRUE(catalog.has_value()) << error;
    const CatalogType& t = catalog->types.at(0);
    EXPECT_EQ(t.maxRangeNm, 2900);
    EXPECT_EQ(t.groundMin.catering, 5);
    EXPECT_EQ(t.groundMin.refuelling, 5);
    EXPECT_EQ(t.groundMin.boarding, 10);
    EXPECT_EQ(t.groundMin.deboarding, 8);
}

TEST(Catalog, RangeAndGroundMinutesRequired) {
    EXPECT_NE(parseError(replaced(k738, "max_range_nm: 2900\n", "")).find("max_range_nm"), std::string::npos);
    EXPECT_NE(parseError(replaced(k738, "ground_min: { catering: 5, refuelling: 5, boarding: 10, deboarding: 8 }\n", ""))
                  .find("ground_min"),
              std::string::npos);
    EXPECT_NE(parseError(replaced(k738, "boarding: 10, ", "")).find("boarding"), std::string::npos);
    EXPECT_NE(parseError(replaced(k738, "max_range_nm: 2900", "max_range_nm: 0")).find("max_range_nm"),
              std::string::npos);
    EXPECT_NE(parseError(replaced(k738, "catering: 5", "catering: 0")).find("catering"), std::string::npos);
    EXPECT_NE(parseError(replaced(k738, "max_range_nm: 2900", "max_range_nm: 0")).find("test.yaml line"),
              std::string::npos);
}

TEST(Catalog, ShippedRangesAndGroundMinutes) {
    const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    const std::map<std::string, int> ranges{{"737-800", 2900},   {"737-800 BCF", 2900}, {"737-800 BBJ2", 5500},
                                            {"777-200ER", 7000}, {"777-300ER", 7350},   {"777F", 4900}};
    ASSERT_EQ(catalog.types.size(), ranges.size());
    for (const auto& [code, range] : ranges) {
        const CatalogType* t = catalog.type(code);
        ASSERT_NE(t, nullptr) << code;
        EXPECT_EQ(t->maxRangeNm, range) << code;
        const bool b737 = t->family == "737";
        EXPECT_EQ(t->groundMin.catering, 5) << code;
        EXPECT_EQ(t->groundMin.refuelling, b737 ? 5 : 8) << code;
        EXPECT_EQ(t->groundMin.boarding, b737 ? 10 : 20) << code;
        EXPECT_EQ(t->groundMin.deboarding, b737 ? 8 : 10) << code;
    }
}
