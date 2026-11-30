// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Naming the runway from the ground roll (D-126), on the probe flights' rolls and the sim's runways at KBFI, KPDX and
// KSFO (tests/data/runways-*.json, from the probe's facility data).

#include <algorithm>
#include <cmath>
#include <fstream>
#include <numbers>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "replay.h"
#include "runway_match.h"

using namespace blocktime;

namespace {

AirportRunways airport(const std::string& icao) {
    std::ifstream in(std::string(BLOCKTIME_SOURCE_DIR "/tests/data/runways-") + icao + ".json");
    return airportRunwaysFromJson(nlohmann::json::parse(in));
}

std::vector<AirportRunways> allAirports() { return {airport("KBFI"), airport("KPDX"), airport("KSFO")}; }

// The takeoff roll: on the ground at 40 kt or more, before the first airborne sample. The landing roll: the same,
// after the last airborne sample.
std::vector<RollPoint> roll(const std::string& fixture, bool takeoff) {
    const auto r = replay::loadReplay(fixture);
    const auto& s = r.samples;
    std::size_t firstAir = 0, lastAir = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i].onGround) continue;
        if (firstAir == 0) firstAir = i;
        lastAir = i;
    }
    std::vector<RollPoint> out;
    const std::size_t from = takeoff ? 0 : lastAir + 1, to = takeoff ? firstAir : s.size();
    for (std::size_t i = from; i < to; ++i)
        if (s[i].onGround && s[i].groundSpeedKt >= 40) out.push_back({s[i].lat, s[i].lon});
    return out;
}

// Moves every point `m` metres toward `bearingDeg`.
std::vector<RollPoint> shifted(std::vector<RollPoint> pts, double m, double bearingDeg) {
    const double b = bearingDeg * std::numbers::pi / 180.0;
    for (auto& p : pts) {
        p.lat += m * std::cos(b) / 111195.0;
        p.lon += m * std::sin(b) / (111195.0 * std::cos(p.lat * std::numbers::pi / 180.0));
    }
    return pts;
}

}  // namespace

TEST(RunwayMatch, NamesTheProbeFlightsRunways) {
    const auto airports = allAirports();
    struct Case {
        std::string fixture;
        bool takeoff;
        std::string icao, runway;
    };
    for (const Case& c : {Case{"replay-kbfi-kpdx.csv", true, "KBFI", "14R"},
                          Case{"replay-kbfi-kpdx.csv", false, "KPDX", "10R"},
                          Case{"replay-kpdx-ksfo.csv", true, "KPDX", "10R"},
                          Case{"replay-kpdx-ksfo.csv", false, "KSFO", "28R"}}) {
        const RunwayName n = nameRunway(airports, roll(c.fixture, c.takeoff));
        EXPECT_EQ(n.icao, c.icao) << c.fixture << (c.takeoff ? " takeoff" : " landing");
        EXPECT_EQ(n.runway, c.runway) << c.fixture << (c.takeoff ? " takeoff" : " landing");
        EXPECT_LT(n.offCentrelineM, 10.0);
        EXPECT_LT(n.offHeadingDeg, 2.0);
    }
}

TEST(RunwayMatch, DirectionPicksTheEnd) {
    auto pts = roll("replay-kbfi-kpdx.csv", true);
    std::reverse(pts.begin(), pts.end());
    EXPECT_EQ(nameRunway(allAirports(), pts).runway, "32L");
}

TEST(RunwayMatch, NoRunwaysGiveNoName) {
    const auto pts = roll("replay-kbfi-kpdx.csv", true);
    EXPECT_EQ(nameRunway({}, pts).runway, "");
    EXPECT_EQ(nameRunway({airport("KSFO")}, pts).runway, "");
    EXPECT_EQ(nameRunway(allAirports(), {}).runway, "");
}

TEST(RunwayMatch, TooFarFromAnyCentreline) {
    // 150 m to the south-west of 14R, away from the parallel 14L.
    const auto pts = shifted(roll("replay-kbfi-kpdx.csv", true), 150, 240);
    EXPECT_EQ(nameRunway(allAirports(), pts).runway, "");
}

TEST(RunwayMatch, ShortRollGivesNoName) {
    auto pts = roll("replay-kbfi-kpdx.csv", true);
    pts.resize(2);  // two samples a second apart at about 45 kt: well under 300 m
    EXPECT_EQ(nameRunway(allAirports(), pts).runway, "");
}

TEST(RunwayMatch, RunwayEndNames) {
    EXPECT_EQ(runwayEndName(3, 0), "03");
    EXPECT_EQ(runwayEndName(10, 2), "10R");
    EXPECT_EQ(runwayEndName(28, 1), "28L");
    EXPECT_EQ(runwayEndName(16, 3), "16C");
}

TEST(RunwayMatch, JsonRoundTrip) {
    const AirportRunways a = airport("KPDX");
    ASSERT_EQ(a.runways.size(), 3u);
    EXPECT_EQ(a.icao, "KPDX");
    EXPECT_EQ(a.runways[1].primaryNumber, 10);
    EXPECT_EQ(a.runways[1].primaryDesignator, 1);
    EXPECT_NEAR(a.runways[1].headingDeg, 119.05, 0.01);
    EXPECT_NEAR(a.runways[1].lengthM, 2996.1, 0.1);
    const AirportRunways back = airportRunwaysFromJson(toJson(a));
    EXPECT_EQ(back.icao, "KPDX");
    ASSERT_EQ(back.runways.size(), 3u);
    EXPECT_EQ(back.runways[2].secondaryNumber, a.runways[2].secondaryNumber);
    EXPECT_DOUBLE_EQ(back.runways[2].lat, a.runways[2].lat);
    EXPECT_DOUBLE_EQ(back.runways[2].widthM, a.runways[2].widthM);
}

// D-262: the displaced thresholds, read with their own facility request.
namespace {

Runway twoEnds(int primary, int primaryDesignator, int secondary, int secondaryDesignator) {
    Runway r;
    r.headingDeg = primary * 10.0;
    r.lengthM = 3000;
    r.widthM = 45;
    r.primaryNumber = primary;
    r.primaryDesignator = primaryDesignator;
    r.secondaryNumber = secondary;
    r.secondaryDesignator = secondaryDesignator;
    return r;
}

}  // namespace

TEST(RunwayMatch, ThresholdJsonRoundTrip) {
    AirportRunways a{"KSAN", {twoEnds(9, 0, 27, 0)}};
    a.runways[0].primaryThreshold = Pavement{300.5, 1};
    const AirportRunways back = airportRunwaysFromJson(toJson(a));
    ASSERT_EQ(back.runways.size(), 1u);
    ASSERT_TRUE(back.runways[0].primaryThreshold);
    EXPECT_DOUBLE_EQ(back.runways[0].primaryThreshold->lengthM, 300.5);
    EXPECT_EQ(back.runways[0].primaryThreshold->enable, 1);
    EXPECT_FALSE(back.runways[0].secondaryThreshold);
}

TEST(RunwayMatch, OldRunwayJsonHasNoThresholds) {
    const AirportRunways a = airport("KBFI");
    ASSERT_FALSE(a.runways.empty());
    for (const Runway& r : a.runways) {
        EXPECT_FALSE(r.primaryThreshold);
        EXPECT_FALSE(r.secondaryThreshold);
    }
}

TEST(RunwayMatch, DisplacedThresholdIgnoresEnable) {
    // D-266: MSFS 2020 reads ENABLE 0 on every PAVEMENT record, KSAN 27's 551 m included; LENGTH is right.
    Runway r;
    EXPECT_FALSE(displacedThresholdM(r, true));
    r.primaryThreshold = Pavement{0.0, 0};
    r.secondaryThreshold = Pavement{551.0, 0};
    EXPECT_DOUBLE_EQ(*displacedThresholdM(r, true), 0.0);
    EXPECT_DOUBLE_EQ(*displacedThresholdM(r, false), 551.0);
}

TEST(RunwayMatch, MergeThresholdsMatchesOnNumbers) {
    AirportRunways a{"KSEA", {twoEnds(9, 0, 27, 0), twoEnds(14, 1, 32, 2)}};
    const nlohmann::json event = {
        {"icao", "KSEA"},
        {"runways",
         {{{"primary_number", 14}, {"primary_designator", 1}, {"secondary_number", 32}, {"secondary_designator", 2},
           {"primary_threshold", {{"length_m", 250.0}, {"enable", 1}}},
           {"secondary_threshold", {{"length_m", 0.0}, {"enable", 0}}}},
          {{"primary_number", 1}, {"primary_designator", 0}, {"secondary_number", 19}, {"secondary_designator", 0},
           {"primary_threshold", {{"length_m", 99.0}, {"enable", 1}}}}}}};
    mergeThresholds(a, event);
    EXPECT_FALSE(a.runways[0].primaryThreshold);
    ASSERT_TRUE(a.runways[1].primaryThreshold);
    EXPECT_DOUBLE_EQ(a.runways[1].primaryThreshold->lengthM, 250);
    ASSERT_TRUE(a.runways[1].secondaryThreshold);
    EXPECT_EQ(a.runways[1].secondaryThreshold->enable, 0);
    // The event's own JSON is the same shape.
    const nlohmann::json again = thresholdsJson(a);
    ASSERT_EQ(again["runways"].size(), 1u);  // only runways with a threshold read
    EXPECT_EQ(again["runways"][0]["primary_number"], 14);
}

// D-262: where the wheels touched, against the landing threshold. A runway at (0, 0), heading 090, 3,000 m long; its
// 09 threshold displaced 300 m, its 27 threshold not. Metres to degrees at the equator, on geo.h's sphere.
namespace {

constexpr double kMPerDegLon = 6371000.0 * std::numbers::pi / 180.0, kMPerDegLat = kMPerDegLon;  // distanceMeters' sphere

Runway equatorRunway() {
    Runway r = twoEnds(9, 0, 27, 0);
    r.headingDeg = 90;
    r.primaryThreshold = Pavement{300, 1};
    r.secondaryThreshold = Pavement{0, 1};
    return r;
}

}  // namespace

TEST(RunwayMatch, TouchdownPastDisplacedThreshold) {
    const auto spot = touchdownSpot(equatorRunway(), true, -5 / kMPerDegLat, -800 / kMPerDegLon);
    ASSERT_TRUE(spot);
    EXPECT_NEAR(spot->pastThresholdM, 400, 1);
    EXPECT_NEAR(spot->offCentrelineM, 5, 0.5);  // south is right of 090
}

TEST(RunwayMatch, TouchdownOnSecondaryEnd) {
    const auto spot = touchdownSpot(equatorRunway(), false, -3 / kMPerDegLat, 1000 / kMPerDegLon);
    ASSERT_TRUE(spot);
    EXPECT_NEAR(spot->pastThresholdM, 500, 1);
    EXPECT_NEAR(spot->offCentrelineM, -3, 0.5);  // south is left of 270
}

TEST(RunwayMatch, TouchdownShortOfThreshold) {
    const auto spot = touchdownSpot(equatorRunway(), true, 0, -1300 / kMPerDegLon);
    ASSERT_TRUE(spot);
    EXPECT_NEAR(spot->pastThresholdM, -100, 1);
}

TEST(RunwayMatch, TouchdownWithoutThreshold) {
    Runway r = equatorRunway();
    r.secondaryThreshold.reset();
    EXPECT_FALSE(touchdownSpot(r, false, 0, 0));
}

TEST(RunwayMatch, NameRunwayKeepsTheRunwayAndEnd) {
    const RunwayName n = nameRunway(allAirports(), roll("replay-kbfi-kpdx.csv", false));
    ASSERT_EQ(n.runway, "10R");
    ASSERT_TRUE(n.matched);
    const int number = n.primaryEnd ? n.matched->primaryNumber : n.matched->secondaryNumber;
    const int designator = n.primaryEnd ? n.matched->primaryDesignator : n.matched->secondaryDesignator;
    EXPECT_EQ(runwayEndName(number, designator), "10R");
    EXPECT_FALSE(nameRunway(allAirports(), {}).matched);
}

// Review fix: a touchdown that isn't on the matched runway (a touch-and-go elsewhere, a wrong match) isn't measured.
TEST(RunwayMatch, TouchdownOffTheRunwayIsNotMeasured) {
    const Runway r = equatorRunway();
    EXPECT_FALSE(touchdownSpot(r, true, 200 / kMPerDegLat, -800 / kMPerDegLon));    // 200 m to the side
    EXPECT_FALSE(touchdownSpot(r, true, 0, -40000 / kMPerDegLon));                // 38 km short
    EXPECT_FALSE(touchdownSpot(r, true, 0, 5000 / kMPerDegLon));                  // past the far end
    EXPECT_TRUE(touchdownSpot(r, true, 0, -2000 / kMPerDegLon));                  // 800 m short: still measured
}
