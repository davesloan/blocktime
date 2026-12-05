// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The dispatcher's frozen day (docs/rotations.md "The dispatcher", D-329, D-337, D-338) on West Coast Hops: legs of
// 1:45, a measured turn of 60 min (45 without deboarding) plus 20 min of slack.

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "catalog.h"
#include "rotation_dispatch.h"
#include "rotation_facts.h"
#include "rotation_fixture.h"
#include "rotation_roll.h"

using namespace blocktime;
using namespace std::chrono;

namespace {

class RotationDispatch : public test::RotationFixture {
protected:
    void SetUp() override {
        RotationFixture::SetUp();
        const auto f = rotationFacts(db_, catalog_, journeyId_);
        ASSERT_TRUE(f.has_value());
        facts_ = *f;
    }

    std::vector<ScheduledLegPlan> plan(const char* dispatch, const char* ready, std::size_t first = 0,
                                       std::vector<GroundInterval> others = {}, std::int64_t ship = 3) {
        DayRequest r;
        r.airplaneId = ship;
        r.dispatchAt = at(dispatch);
        r.readyAt = at(ready);
        r.firstLeg = first;
        r.others = std::move(others);
        return planDay(facts_, config_, r);
    }

    static std::vector<std::string> outs(const std::vector<ScheduledLegPlan>& day) {
        std::vector<std::string> v;
        for (const ScheduledLegPlan& l : day) v.push_back(formatInstant(l.out));
        return v;
    }

    // No two ships' ground intervals at one airport closer than the spacing.
    void expectSpaced(const std::vector<GroundInterval>& a, const std::vector<GroundInterval>& b) {
        for (const GroundInterval& x : a) {
            for (const GroundInterval& y : b) {
                if (x.icao != y.icao) continue;
                const bool clear = x.from >= y.to + minutes(30) || y.from >= x.to + minutes(30);
                EXPECT_TRUE(clear) << x.icao << " " << formatInstant(x.from) << "-" << formatInstant(x.to) << " vs "
                                   << formatInstant(y.from) << "-" << formatInstant(y.to);
            }
        }
    }

    Catalog catalog_ = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    RotationConfig config_;
    RotationFacts facts_;
};

TEST_F(RotationDispatch, FullDay) {
    const auto day = plan("2026-12-04T12:30:00Z", "2026-12-04T12:30:00Z");
    EXPECT_EQ(outs(day), (std::vector<std::string>{"2026-12-04T12:30:00Z", "2026-12-04T15:35:00Z",
                                                   "2026-12-04T18:40:00Z", "2026-12-04T21:45:00Z",
                                                   "2026-12-05T00:50:00Z", "2026-12-05T03:55:00Z"}));
    ASSERT_EQ(day.size(), 6u);
    for (const ScheduledLegPlan& l : day) EXPECT_EQ(l.in - l.out, seconds(6300));
    EXPECT_EQ(day[0].leg, 0u);
    EXPECT_EQ(day[4].leg, 0u);
    EXPECT_EQ(day[5].leg, 1u);
}

TEST_F(RotationDispatch, FiveMinuteGrid) {
    const auto day = plan("2026-12-04T12:30:00Z", "2026-12-04T12:31:10Z");
    ASSERT_FALSE(day.empty());
    EXPECT_EQ(formatInstant(day[0].out), "2026-12-04T12:35:00Z");
}

TEST_F(RotationDispatch, CurfewInOriginZone) {
    // KPHX is UTC-7 all year: 22:55 local is 05:55Z.
    const auto late = plan("2026-12-05T05:55:00Z", "2026-12-05T05:55:00Z", 1);
    ASSERT_EQ(late.size(), 1u);
    EXPECT_EQ(formatInstant(late[0].out), "2026-12-05T05:55:00Z");
    EXPECT_TRUE(plan("2026-12-05T06:00:00Z", "2026-12-05T06:00:00Z", 1).empty());
}

TEST_F(RotationDispatch, ConnectingThroughNight) {
    const std::int64_t chain = createLoop("Chain Loop", 1400, {3});
    const auto view = loadJourney(db_, chain);
    for (std::size_t i = 0; i < view->legs.size(); ++i) flyLeg(view->legs[i], 5 + static_cast<int>(i));
    ASSERT_TRUE(db_.exec("UPDATE flight SET cargo_lb = 1500 WHERE flight_id = (SELECT flight_id FROM"
                         " journey_leg_flight WHERE journey_leg_id = " + std::to_string(view->legs[2].id) + ")"));
    const auto f = rotationFacts(db_, catalog_, chain);
    ASSERT_TRUE(f.has_value());
    facts_ = *f;
    // Leg 2 out of KPHX at 22:30 MST (05:30Z); leg 3 connects at KOAK after 20 min + 20 slack: 07:55Z, 11:55 PM PST.
    const auto day = plan("2026-12-05T05:30:00Z", "2026-12-05T05:30:00Z", 1);
    EXPECT_EQ(outs(day), (std::vector<std::string>{"2026-12-05T05:30:00Z", "2026-12-05T07:55:00Z"}));
    ASSERT_EQ(day.size(), 2u);
    EXPECT_EQ(day[1].load.cabins.size(), day[0].load.cabins.size());
    for (std::size_t c = 0; c < day[0].load.cabins.size(); ++c) {
        EXPECT_EQ(day[1].load.cabins[c].passengers, day[0].load.cabins[c].passengers);
    }
    EXPECT_EQ(day[1].load.cargoLb, day[0].load.cargoLb);
    EXPECT_LE(day[0].load.cargoLb, 1500);
}

TEST_F(RotationDispatch, FreighterRunsADay) {
    facts_.role = "freighter";
    facts_.layout.role = "freighter";
    const auto day = plan("2026-12-04T12:30:00Z", "2026-12-04T12:30:00Z");
    ASSERT_GT(day.size(), 6u) << "no curfew";
    EXPECT_LT(day.back().out, at("2026-12-05T12:30:00Z"));
    EXPECT_GE(day.back().out + seconds(6300) + minutes(80), at("2026-12-05T12:30:00Z"));
    for (const ScheduledLegPlan& l : day) EXPECT_TRUE(l.load.cabins.empty());
}

TEST_F(RotationDispatch, TwoShipsSameAirport) {
    const auto first = plan("2026-12-04T12:30:00Z", "2026-12-04T12:30:00Z");
    const auto mine = groundIntervals(facts_, config_, first);
    const auto second = plan("2026-12-04T12:30:00Z", "2026-12-04T12:30:00Z", 0, mine, 4);
    ASSERT_GE(second.size(), 4u);
    EXPECT_EQ(formatInstant(second[0].out), "2026-12-04T14:20:00Z");
    expectSpaced(mine, groundIntervals(facts_, config_, second));
}

TEST_F(RotationDispatch, HeldAtPreviousAirport) {
    const auto day = plan("2026-12-04T12:30:00Z", "2026-12-04T12:30:00Z", 0,
                          {{"KOAK", at("2026-12-04T17:40:00Z"), at("2026-12-04T18:40:00Z")}});
    ASSERT_GE(day.size(), 2u);
    EXPECT_EQ(formatInstant(day[1].out), "2026-12-04T17:25:00Z");
    EXPECT_EQ(formatInstant(day[1].in), "2026-12-04T19:10:00Z");
}

TEST_F(RotationDispatch, LoadsCappedAndBellyOff) {
    const auto day = plan("2026-12-04T12:30:00Z", "2026-12-04T12:30:00Z");
    ASSERT_FALSE(day.empty());
    for (const ScheduledLegPlan& l : day) {
        for (const CabinLoad& c : l.load.cabins) EXPECT_LE(c.passengers, c.cabinClass == "first" ? 12 : 138);
        EXPECT_LE(l.load.cargoLb, 2000);
    }
    const auto again = plan("2026-12-04T12:30:00Z", "2026-12-04T12:30:00Z");
    for (std::size_t i = 0; i < day.size(); ++i) {
        EXPECT_EQ(again[i].load.cargoLb, day[i].load.cargoLb);
        for (std::size_t c = 0; c < day[i].load.cabins.size(); ++c) {
            EXPECT_EQ(again[i].load.cabins[c].passengers, day[i].load.cabins[c].passengers);
        }
    }
    facts_.bellyCargo = false;
    for (const ScheduledLegPlan& l : plan("2026-12-04T12:30:00Z", "2026-12-04T12:30:00Z")) EXPECT_EQ(l.load.cargoLb, 0);
}

TEST(RotationRoll, SeededRollStable) {
    const auto t = sys_seconds{seconds{1'800'000'000}};
    Roll a = seededRoll("load", 1, 7, t), b = seededRoll("load", 1, 7, t), c = seededRoll("load", 2, 7, t);
    std::vector<double> va, vb, vc;
    for (int i = 0; i < 3; ++i) {
        va.push_back(a());
        vb.push_back(b());
        vc.push_back(c());
    }
    EXPECT_EQ(va, vb);
    EXPECT_NE(va, vc);
    for (double v : va) {
        EXPECT_GE(v, 0.0);
        EXPECT_LT(v, 1.0);
    }
}

}  // namespace
