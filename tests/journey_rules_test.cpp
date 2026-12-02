// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <map>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "journey_rules.h"

using namespace blocktime;

namespace {

struct Ap {
    double lat, lon;
};
const std::map<std::string, Ap> kAirports{
    {"KBOS", {42.3643, -71.0052}}, {"CYYR", {53.3192, -60.4258}}, {"BIKF", {63.985, -22.6056}},
    {"EIDW", {53.4213, -6.2701}},  {"KSAN", {32.7336, -117.1897}}, {"KSLC", {40.7884, -111.9778}},
    {"KABQ", {35.0402, -106.6091}},
};

// The legs of a loop through `route` (start first, last == start), with the given legs connecting (1-based).
std::vector<PlannedLeg> loop(const std::vector<std::string>& route, const std::vector<int>& connecting = {}) {
    std::vector<PlannedLeg> legs;
    for (std::size_t i = 1; i < route.size(); ++i) {
        const Ap& a = kAirports.at(route[i - 1]);
        const Ap& b = kAirports.at(route[i]);
        PlannedLeg leg{route[i - 1], route[i], a.lat, a.lon, b.lat, b.lon};
        for (int c : connecting) leg.connecting = leg.connecting || c == static_cast<int>(i);
        legs.push_back(leg);
    }
    return legs;
}

std::vector<double> courses(std::initializer_list<double> c) { return c; }

}  // namespace

TEST(JourneyRules, DavesNumberingExample) {
    std::string error;
    const auto numbers = assignFlightNumbers(1200, SkippedDigits{(1u << 3) | (1u << 9)},
                                             courses({90, 90, 90, 90, 90, 90, 225, 90, 90}), 0, 0, &error);
    ASSERT_TRUE(numbers.has_value()) << error;
    EXPECT_EQ(*numbers, (std::vector<int>{1201, 1205, 1207, 1211, 1215, 1217, 1218, 1221, 1225}));
}

TEST(JourneyRules, CourseParity) {
    EXPECT_TRUE(oddCourse(0));
    EXPECT_TRUE(oddCourse(179.9));
    EXPECT_FALSE(oddCourse(180));
    EXPECT_FALSE(oddCourse(359.9));
}

TEST(JourneyRules, RenumberFrom) {
    std::string error;
    const auto numbers = assignFlightNumbers(1200, SkippedDigits{(1u << 3) | (1u << 9)},
                                             courses({90, 90, 90, 90, 90, 90, 225, 90, 90}), 4, 1211, &error);
    ASSERT_TRUE(numbers.has_value()) << error;
    EXPECT_EQ(*numbers, (std::vector<int>{1215, 1217, 1218, 1221, 1225}));
}

TEST(JourneyRules, PastNineThousandNineHundredNinetyNine) {
    std::string error;
    EXPECT_FALSE(assignFlightNumbers(9995, {}, courses({90, 90, 90, 90, 90}), 0, 0, &error).has_value());
    EXPECT_EQ(error, "Leg 4's flight number would pass 9999.");  // 9995, 9997, 9999, then none
}

TEST(JourneyRules, EveryOddDigitSkipped) {
    std::string error;
    EXPECT_FALSE(assignFlightNumbers(1200, SkippedDigits{0b1010101010}, courses({90}), 0, 0, &error).has_value());
    EXPECT_EQ(error, "Every odd last digit is skipped, and leg 1 needs one.");
    EXPECT_FALSE(
        assignFlightNumbers(1200, SkippedDigits{0b0101010101}, courses({90, 270}), 0, 0, &error).has_value());
    EXPECT_EQ(error, "Every even last digit is skipped, and leg 2 needs one.");
}

TEST(JourneyRules, FirstBelowHundred) {
    std::string error;
    EXPECT_FALSE(assignFlightNumbers(99, {}, courses({90}), 0, 0, &error).has_value());
    EXPECT_EQ(error, "The starting flight number must be 100 to 9999.");
    EXPECT_FALSE(assignFlightNumbers(10000, {}, courses({90}), 0, 0, &error).has_value());
    EXPECT_EQ(error, "The starting flight number must be 100 to 9999.");
}

TEST(JourneyRules, CheckJourney) {
    const JourneyCheck south = checkJourney("KSAN", loop({"KSAN", "KSLC", "KABQ", "KSLC", "KSAN"}));
    EXPECT_EQ(south.legs, 4);
    EXPECT_TRUE(south.enoughLegs);
    EXPECT_TRUE(south.closesLoop);
    EXPECT_FALSE(south.farEnough);
    EXPECT_LT(south.totalNm, 2000);
    EXPECT_FALSE(south.ok());

    const auto atlantic = loop({"KBOS", "CYYR", "BIKF", "EIDW", "BIKF", "CYYR", "KBOS"}, {2, 3, 5, 6});
    const JourneyCheck check = checkJourney("KBOS", atlantic);
    EXPECT_TRUE(check.ok());
    EXPECT_GT(check.totalNm, 2000);

    auto open = atlantic;
    open.pop_back();
    EXPECT_FALSE(checkJourney("KBOS", open).closesLoop);

    EXPECT_FALSE(checkJourney("KBOS", loop({"KBOS", "CYYR", "BIKF", "KBOS"})).enoughLegs);

    auto firstConnecting = atlantic;
    firstConnecting[0].connecting = true;
    EXPECT_FALSE(checkJourney("KBOS", firstConnecting).firstNotConnecting);
    EXPECT_FALSE(checkJourney("KBOS", firstConnecting).ok());

    auto broken = atlantic;  // leg 3 doesn't start where leg 2 ended
    broken[2].originIcao = "KSAN";
    EXPECT_FALSE(checkJourney("KBOS", broken).closesLoop);
}
