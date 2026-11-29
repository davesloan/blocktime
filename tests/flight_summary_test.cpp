// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Flight Summary's readouts against the plan and its progress card (D-235, D-263). The database parts
// (flightPlanFacts, hours and cash as of a flight) are tested in flight_settlement_test.cpp on settled flights.

#include <optional>

#include <gtest/gtest.h>

#include "flight_summary.h"

using namespace blocktime;

namespace {

FlightView flight() {
    FlightView f;
    f.blockOutAt = "2026-11-25T10:23:00Z";
    f.blockInAt = "2026-11-25T12:11:00Z";
    f.blockS = 6480;
    f.fuelOutLb = 20000;
    f.fuelInLb = 13960;
    return f;
}

PlanFacts plan() { return PlanFacts{6240, 5899, 40000}; }

}  // namespace

TEST(FlightSummary, ReadoutsAgainstPlan) {
    const auto r = summaryReadouts(flight(), plan(), 365.2);
    ASSERT_EQ(r.size(), 3u);
    EXPECT_EQ(r[0].label, "BLOCK");
    EXPECT_EQ(r[0].value, "1:48");
    EXPECT_EQ(r[0].sub, "plan 1:44 · +4m");
    EXPECT_TRUE(r[0].over);
    EXPECT_EQ(r[1].label, "FUEL USED");
    EXPECT_EQ(r[1].value, "6,040");
    EXPECT_EQ(r[1].unit, "lb");
    EXPECT_EQ(r[1].sub, "plan 5,899 · +141");
    EXPECT_TRUE(r[1].over);
    EXPECT_EQ(r[2].label, "OUT · IN");
    EXPECT_EQ(r[2].value, "10:23 AM · 12:11 PM");  // the test program shows UTC
    EXPECT_EQ(r[2].sub, "FL400 · 365 nm");
    EXPECT_FALSE(r[2].over);
}

TEST(FlightSummary, ReadoutsUnderPlanNotOver) {
    FlightView f = flight();
    f.blockS = 6240 - 180;
    f.fuelInLb = 20000 - 5800;
    const auto r = summaryReadouts(f, plan(), 365);
    EXPECT_EQ(r[0].sub, "plan 1:44 · −3m");
    EXPECT_FALSE(r[0].over);
    EXPECT_EQ(r[1].sub, "plan 5,899 · −99");
    EXPECT_FALSE(r[1].over);
}

TEST(FlightSummary, OnPlan) {
    FlightView f = flight();
    f.blockS = 6240;
    EXPECT_EQ(summaryReadouts(f, plan(), 365)[0].sub, "plan 1:44 · on plan");
}

TEST(FlightSummary, NoTaxiFuelNoBurnLine) {
    PlanFacts p = plan();
    p.burnLb.reset();
    const auto r = summaryReadouts(flight(), p, 365);
    EXPECT_EQ(r[0].sub, "plan 1:44 · +4m");
    EXPECT_EQ(r[1].sub, "");
}

TEST(FlightSummary, NoPlanRow) {
    const auto r = summaryReadouts(flight(), std::nullopt, 365.4);
    EXPECT_EQ(r[0].sub, "");
    EXPECT_EQ(r[1].sub, "");
    EXPECT_EQ(r[2].sub, "365 nm");
    EXPECT_EQ(summaryReadouts(flight(), std::nullopt, std::nullopt)[2].sub, "");
}

TEST(FlightSummary, LowCruiseInFeet) {
    PlanFacts p = plan();
    p.cruiseAltitudeFt = 15000;
    EXPECT_EQ(summaryReadouts(flight(), p, std::nullopt)[2].sub, "15,000 ft");
}

TEST(FlightSummary, ProgressToNextSlot) {
    const Progress p = progressFor(46.2, 48.0);
    EXPECT_EQ(progressHoursText(p), "48.0 h flown");
    EXPECT_EQ(progressShareText(p), "+1.8");
    EXPECT_EQ(progressSlotText(p), "slot 7 at 50 h");
    EXPECT_DOUBLE_EQ(p.slotFromHours, 40);
    EXPECT_DOUBLE_EQ(p.nextSlotHours, 50);
    EXPECT_FALSE(p.allOpen);
}

TEST(FlightSummary, AllSlotsOpen) {
    const Progress p = progressFor(199, 200);
    EXPECT_TRUE(p.allOpen);
    EXPECT_EQ(progressSlotText(p), "All 20 slots open");
}
