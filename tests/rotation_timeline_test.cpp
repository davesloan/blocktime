// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A background leg's rolled timeline (D-331, D-334, D-338) on West Coast Hops' leg 1: block out to takeoff 6 min,
// airborne 95, landing to block in 4; fuel out 18,000 lb, used 9,000.

#include <cmath>

#include <gtest/gtest.h>

#include "catalog.h"
#include "rotation_facts.h"
#include "rotation_fixture.h"
#include "rotation_roll.h"
#include "rotation_timeline.h"

using namespace blocktime;
using namespace std::chrono;

namespace {

using Instant = sys_seconds;

class RotationTimeline : public test::RotationFixture {
protected:
    void SetUp() override {
        RotationFixture::SetUp();
        const auto f = rotationFacts(db_, catalog_, journeyId_);
        ASSERT_TRUE(f.has_value());
        facts_ = *f;
    }
    const RotationLeg& leg() const { return facts_.legs[0]; }
    LegTimeline roll(Instant scheduled, Instant ready, int fuelOnBoard = 4000, int seed = 0) {
        return rollTimeline(leg(), config_, scheduled, ready, TaxiBase{6 * 60, 4 * 60}, fuelOnBoard,
                            seededRoll("fly", 3, leg().journeyLegId, scheduled + seconds(seed)));
    }

    Catalog catalog_ = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    RotationConfig config_;
    RotationFacts facts_;
};

TEST_F(RotationTimeline, NeverBeforeSchedule) {
    const Instant scheduled = at("2026-12-04T12:30:00Z");
    EXPECT_EQ(roll(scheduled, scheduled - minutes(10)).blockOut, scheduled);
    EXPECT_EQ(roll(scheduled, scheduled + minutes(10)).blockOut, scheduled + minutes(10));
}

TEST_F(RotationTimeline, VariationInRange) {
    const Instant scheduled = at("2026-12-04T12:30:00Z");
    int longs = 0;
    for (int i = 0; i < 1000; ++i) {
        const LegTimeline t = roll(scheduled, scheduled, 4000, i);
        const auto taxiOut = t.takeoff - t.blockOut, airborne = t.landing - t.takeoff, taxiIn = t.blockIn - t.landing;
        const bool shortish = taxiOut >= minutes(5) && taxiOut <= minutes(9);
        const bool longer = taxiOut >= minutes(16) && taxiOut <= minutes(26);
        EXPECT_TRUE(shortish || longer) << taxiOut.count();
        if (longer) ++longs;
        EXPECT_GE(airborne, seconds(static_cast<int>(95 * 60 * 0.95) - 1));
        EXPECT_LE(airborne, seconds(static_cast<int>(95 * 60 * 1.05) + 1));
        EXPECT_GE(taxiIn, minutes(2));
        EXPECT_LE(taxiIn, minutes(7));
    }
    EXPECT_GE(longs, 80);
    EXPECT_LE(longs, 120);
}

TEST_F(RotationTimeline, PhasesMappedBySegment) {
    const LegTimeline t = roll(at("2026-12-04T12:30:00Z"), at("2026-12-04T12:30:00Z"));
    ASSERT_EQ(t.phases.size(), leg().phases.size());
    for (std::size_t i = 0; i < t.phases.size(); ++i) {
        EXPECT_EQ(t.phases[i].first, leg().phases[i].phase);
        if (i > 0) EXPECT_GE(t.phases[i].second, t.phases[i - 1].second);
    }
    EXPECT_EQ(t.phases.front().second, t.blockOut);
    EXPECT_EQ(t.phases[2].first, "takeoff");
    EXPECT_EQ(t.phases[2].second, t.takeoff);
    EXPECT_EQ(t.phases[7].first, "landing");
    EXPECT_EQ(t.phases[7].second, t.landing);
    EXPECT_EQ(t.phases.back().second, t.blockIn);
    // Cruise started 24 of 95 airborne minutes in.
    const double share = static_cast<double>((t.phases[4].second - t.takeoff).count()) /
                         static_cast<double>((t.landing - t.takeoff).count());
    EXPECT_NEAR(share, 24.0 / 95.0, 0.001);
}

TEST_F(RotationTimeline, Fuel) {
    const Instant s = at("2026-12-04T12:30:00Z");
    const LegTimeline low = roll(s, s, 4000);
    EXPECT_EQ(low.fuelOnRecordLb, 4000);
    EXPECT_EQ(low.fuelOutLb, 18000);
    const double air = static_cast<double>((low.landing - low.takeoff).count());
    EXPECT_EQ(low.fuelInLb, 18000 - static_cast<int>(std::lround(9000 * air / (95 * 60))));
    const LegTimeline high = roll(s, s, 20000);
    EXPECT_EQ(high.fuelOutLb, 20000) << "nothing added";
}

TEST_F(RotationTimeline, GroundVaried) {
    const RotationLeg& next = facts_.legs[1];
    for (int i = 0; i < 200; ++i) {
        const Roll r = seededRoll("fly", 3, next.journeyLegId, at("2026-12-04T12:30:00Z") + seconds(i));
        const int after = rollGroundS(next, config_, true, r);
        EXPECT_GE(after, 51 * 60);
        EXPECT_LE(after, 69 * 60);
        const int prep = rollGroundS(next, config_, false, r);
        EXPECT_GE(prep, 39 * 60);
        EXPECT_LE(prep, 51 * 60);
    }
}

}  // namespace
