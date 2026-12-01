// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// LiveFlight (review 3.3, D-301): the one copy of the flight on show, on Dave's KSAN → KSJC plan.

#include "live_flight.h"

#include <chrono>
#include <fstream>
#include <iterator>
#include <string>

#include <gtest/gtest.h>

#include "event_log.h"
#include "simbrief.h"

using namespace blocktime;
using namespace std::chrono_literals;

namespace {

std::string fixture(const char* name) {
    std::ifstream in(std::string(BLOCKTIME_SOURCE_DIR "/tests/data/") + name, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

const TimePoint kOut = *parseUtc("2026-11-25T18:43:04Z");

PlannedFlightView ksjc() {
    PlannedFlightView v;
    v.origin = "KSAN";
    v.destination = "KSJC";
    v.flightNumber = "1280";
    v.plannedAt = "2026-11-25T18:00:00Z";
    v.planFixes = parsePlanFixes(fixture("ofp-ksan-ksjc-navlog.json"));
    v.route.push_back({32.7336, -117.19});
    for (const PlanFix& f : v.planFixes) v.route.push_back(f.at);
    v.route.push_back({37.3626, -121.929});
    v.taxiOutS = 540;
    v.taxiInS = 120;
    SimbriefPlan p;
    p.requestId = "r1";
    v.plan = p;
    PlanBrief b;
    b.rampLb = 13439;
    b.taxiLb = 500;
    v.brief = b;
    return v;
}

BlockOut blockOut() {
    BlockOut e;
    e.flightId = formatUtc(kOut);
    e.time = kOut;
    return e;
}

BlockIn blockIn(TimePoint at, const std::string& parking = "Gate 4") {
    BlockIn e;
    e.flightId = formatUtc(kOut);
    e.time = at;
    e.parking = parking;
    return e;
}

nlohmann::json at(TimePoint t) { return {{"time", formatUtc(t)}}; }

TelemetrySample sampleAt(double lat, double lon, double fuelLb) {
    TelemetrySample s{};
    s.latitudeDeg = lat;
    s.longitudeDeg = lon;
    s.fuelTotalLb = fuelLb;
    return s;
}

// Airborne a little way up the route.
LiveFlight flying() {
    LiveFlight f;
    f.setFlight(ksjc());
    f.onBlockEvent(blockOut());
    f.onEvent("phase_changed", {{"phase", "takeoff"}});
    f.onEvent("liftoff", at(kOut + 10min));
    f.onSample(sampleAt(33.0, -117.4, 12000), kOut + 15min);
    return f;
}

}  // namespace

TEST(LiveFlight, SameFlightKeepsState) {
    LiveFlight f = flying();
    const double flown = f.progress().flownNm();
    ASSERT_GT(flown, 0);
    PlannedFlightView again = ksjc();
    again.acceptedAt = "2026-11-25T18:30:00Z";  // accepting it doesn't make it a different flight
    const int generation = f.generation();
    EXPECT_FALSE(f.setFlight(again));
    EXPECT_EQ(f.generation(), generation);
    EXPECT_EQ(f.progress().flownNm(), flown);
    EXPECT_TRUE(f.liftoff().has_value());
    EXPECT_EQ(f.phase(), "takeoff");
}

TEST(LiveFlight, DifferentFlightStartsOver) {
    LiveFlight f = flying();
    f.onBlockEvent(blockIn(kOut + 70min));
    PlannedFlightView next = ksjc();
    next.plan->requestId = "r2";  // a new plan
    const int generation = f.generation();
    EXPECT_TRUE(f.setFlight(next));
    EXPECT_EQ(f.generation(), generation + 1);
    EXPECT_EQ(f.phase(), "");
    EXPECT_FALSE(f.airborne());
    EXPECT_FALSE(f.liftoff().has_value());
    EXPECT_FALSE(f.blockOut().has_value());
    EXPECT_FALSE(f.blockIn().has_value());
    EXPECT_EQ(f.progress().flownNm(), 0);
}

TEST(LiveFlight, NewPlanWhileOpenKeepsTheBlockOut) {
    LiveFlight f = flying();
    PlannedFlightView next = ksjc();
    next.plan->requestId = "r2";
    EXPECT_TRUE(f.setFlight(next));
    EXPECT_EQ(f.blockOut(), kOut);
}

TEST(LiveFlight, NoViewKeepsTheHeldFlight) {
    LiveFlight f = flying();
    EXPECT_FALSE(f.setFlight(std::nullopt));
    ASSERT_TRUE(f.flight().has_value());
    EXPECT_EQ(f.flight()->destination, "KSJC");
}

TEST(LiveFlight, EventsSetTheTimes) {
    LiveFlight f;
    f.setFlight(ksjc());
    f.onBlockEvent(blockOut());
    EXPECT_FALSE(f.airborne());
    f.onEvent("liftoff", at(kOut + 10min));
    EXPECT_TRUE(f.airborne());
    EXPECT_EQ(f.liftoff(), kOut + 10min);
    f.onEvent("touchdown", at(kOut + 60min));
    EXPECT_EQ(f.touchdown(), kOut + 60min);
    EXPECT_TRUE(f.touchedDown());
    f.onEvent("liftoff", at(kOut + 61min));  // only in tests: clears the touchdown
    EXPECT_FALSE(f.touchdown().has_value());
    EXPECT_FALSE(f.touchedDown());
    f.onEvent("touchdown", nlohmann::json::object());  // no time: touched down all the same
    EXPECT_TRUE(f.touchedDown());
    EXPECT_FALSE(f.touchdown().has_value());
    f.onEvent("phase_changed", {{"phase", "cruise"}});
    EXPECT_EQ(f.phase(), "cruise");
}

TEST(LiveFlight, BlockEventsSetTimesAndParking) {
    LiveFlight f = flying();
    EXPECT_EQ(f.blockOut(), kOut);
    f.onBlockEvent(blockIn(kOut + 70min, "Gate 11"));
    EXPECT_EQ(f.blockIn(), kOut + 70min);
    EXPECT_EQ(f.blockInParking(), "Gate 11");
    EXPECT_FALSE(f.airborne());
    EXPECT_DOUBLE_EQ(f.progress().share(), 1.0);
    f.onBlockEvent(FlightInterrupted{formatUtc(kOut), "sim_stopped"});
    EXPECT_FALSE(f.blockOut().has_value());
    EXPECT_FALSE(f.blockIn().has_value());
}

TEST(LiveFlight, OnTheGroundTheRouteDoesNotMove) {
    LiveFlight f;
    f.setFlight(ksjc());
    f.onBlockEvent(blockOut());
    f.onSample(sampleAt(33.0, -117.4, 13000), kOut + 5min);
    EXPECT_EQ(f.progress().flownNm(), 0);
    EXPECT_FALSE(f.sampleAt().has_value());
    EXPECT_EQ(f.fuelLb(), 13000);
}

TEST(LiveFlight, PredictionsAreWhatPredictGives) {
    const LiveFlight f = flying();
    const PlannedFlightView v = ksjc();
    FlightNow now{kOut + 16min};
    now.blockOut = kOut;
    now.liftoff = kOut + 10min;
    now.now = kOut + 15min;  // airborne: the latest sample's time
    now.flownNm = f.progress().flownNm();
    now.fuelLb = 12000;
    now.phase = "takeoff";
    const Predictions expected = predict(f.timeline(), TaxiTimes{540, 120}, now);
    const Predictions got = f.predictions(kOut + 16min);
    EXPECT_EQ(got.arrival, expected.arrival);
    EXPECT_EQ(got.tocNm, expected.tocNm);
    EXPECT_EQ(got.todAt, expected.todAt);
    EXPECT_EQ(got.fuelAtLandingLb, expected.fuelAtLandingLb);
    EXPECT_EQ(got.planFuelLb, expected.planFuelLb);
    EXPECT_TRUE(got.arrival.has_value());
}

TEST(LiveFlight, NoPredictionsForASummaryReadAtStartup) {
    LiveFlight f;
    f.setFlight(ksjc(), true);
    EXPECT_TRUE(f.settledBefore());
    EXPECT_DOUBLE_EQ(f.progress().share(), 1.0);
    EXPECT_FALSE(f.predictions(kOut).arrival.has_value());
}

TEST(LiveFlight, PreFlightLogIsFed) {
    LiveFlight f;
    f.setFlight(ksjc());
    f.onEvent("atis", {{"icao", "KSAN"}, {"letter", "B"}});
    ASSERT_NE(f.preflight().atis(), nullptr);
    EXPECT_EQ((*f.preflight().atis())["letter"], "B");
    f.onBlockEvent(blockOut());
    EXPECT_TRUE(f.preflight().blockedOut());
}
