// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// RouteMarks (D-273): the header's TOC, step and TOD ticks, at the plan's places until flown, then where they happened.

#include <cmath>
#include <optional>
#include <ostream>
#include <vector>

#include <gtest/gtest.h>

#include "route_marks.h"

using namespace blocktime;

namespace {

// The marks as (kind, share, reached), for one EXPECT_EQ.
struct M {
    MarkKind kind;
    double share;
    bool reached;
    bool operator==(const M& o) const {
        return kind == o.kind && std::abs(share - o.share) < 1e-9 && reached == o.reached;
    }
};

std::vector<M> marks(const RouteMarks& r) {
    std::vector<M> out;
    for (const RouteMark& m : r.marks()) out.push_back({m.kind, m.share, m.reached});
    return out;
}

// 30 steady samples at one place: the airplane has settled on its level.
void settle(RouteMarks& r, double share, double altitudeFt) {
    for (int i = 0; i < 30; ++i) r.onCruiseSample(share, altitudeFt, 0);
}

// Level at `level` from share `from` to `to`, one sample every 0.01.
void level(RouteMarks& r, double from, double to, double altitudeFt) {
    for (double s = from; s <= to + 1e-9; s += 0.01) r.onCruiseSample(s, altitudeFt, 0);
}

}  // namespace

void PrintTo(const M& m, std::ostream* os) {
    *os << "{" << static_cast<int>(m.kind) << " " << m.share << " " << (m.reached ? "reached" : "planned") << "}";
}

TEST(RouteMarks, ParsesStepClimbs) {
    const std::vector<PlannedStep> steps = parseStepClimbs("KTPA/0320/CIGAR/0340");
    ASSERT_EQ(steps.size(), 1u);
    EXPECT_EQ(steps[0].fix, "CIGAR");
    EXPECT_EQ(steps[0].altitudeFt, 34000);
    EXPECT_TRUE(parseStepClimbs("KSAN/0350/LTO/0170").empty());  // flight 10's planned step down
    EXPECT_TRUE(parseStepClimbs("KTPA/0320").empty());
    EXPECT_TRUE(parseStepClimbs("").empty());
}

TEST(RouteMarks, PlannedPlacesUntilReached) {
    const RouteMarks r(0.20, {0.50}, 0.80);
    EXPECT_EQ(marks(r), (std::vector<M>{{MarkKind::Toc, 0.20, false}, {MarkKind::Step, 0.50, false},
                                        {MarkKind::Tod, 0.80, false}}));
}

TEST(RouteMarks, TocMovesToCruise) {
    RouteMarks r(0.20, {}, 0.80);
    r.onPhase("cruise", 0.17, 32010);
    EXPECT_EQ(marks(r), (std::vector<M>{{MarkKind::Toc, 0.17, true}, {MarkKind::Tod, 0.80, false}}));
}

TEST(RouteMarks, TodMovesToDescent) {
    RouteMarks r(0.20, {}, 0.80);
    r.onPhase("cruise", 0.17, 32000);
    r.onPhase("descent", 0.84, 32000);
    EXPECT_EQ(marks(r), (std::vector<M>{{MarkKind::Toc, 0.17, true}, {MarkKind::Tod, 0.84, true}}));
}

TEST(RouteMarks, PlannedStepFlown) {
    RouteMarks r(0.20, {0.50}, 0.80);
    r.onPhase("cruise", 0.20, 32000);
    settle(r, 0.20, 32000);
    level(r, 0.21, 0.46, 32050);
    r.onCruiseSample(0.47, 32500, 1000);
    r.onCruiseSample(0.48, 33100, 1000);
    EXPECT_EQ(marks(r), (std::vector<M>{{MarkKind::Toc, 0.20, true}, {MarkKind::Step, 0.46, true},
                                        {MarkKind::Tod, 0.80, false}}));
}

TEST(RouteMarks, UnplannedStepAdded) {
    RouteMarks r(0.20, {}, 0.80);
    r.onPhase("cruise", 0.20, 32000);
    level(r, 0.21, 0.60, 32000);
    r.onCruiseSample(0.61, 33000, 1000);
    EXPECT_EQ(marks(r), (std::vector<M>{{MarkKind::Toc, 0.20, true}, {MarkKind::Step, 0.60, true},
                                        {MarkKind::Tod, 0.80, false}}));
}

TEST(RouteMarks, OneStepForOneClimb) {
    RouteMarks r(0.20, {}, 0.80);
    r.onPhase("cruise", 0.20, 32000);
    settle(r, 0.20, 32000);
    level(r, 0.21, 0.40, 32000);
    for (int i = 1; i <= 8; ++i) r.onCruiseSample(0.40 + i * 0.001, 32000 + i * 500, 1500);  // FL320 to FL360
    for (int i = 0; i < 40; ++i) r.onCruiseSample(0.41 + i * 0.001, 36000, 0);
    level(r, 0.46, 0.60, 36000);
    std::vector<M> got = marks(r);
    ASSERT_EQ(got.size(), 3u);
    EXPECT_EQ(got[1], (M{MarkKind::Step, 0.40, true}));
    // Settled at FL360, a later climb to FL380 is a second step.
    r.onCruiseSample(0.61, 37000, 1000);
    EXPECT_EQ(marks(r).size(), 4u);
}

TEST(RouteMarks, StepDownMakesNoMark) {
    RouteMarks r(0.20, {}, 0.80);
    r.onPhase("cruise", 0.20, 32000);
    level(r, 0.21, 0.40, 32000);
    r.onCruiseSample(0.41, 31500, -1000);
    r.onCruiseSample(0.42, 31000, -1000);
    for (int i = 0; i < 40; ++i) r.onCruiseSample(0.43 + i * 0.001, 31000, 0);
    // Back up to FL320 from the new level FL310 is a step.
    level(r, 0.48, 0.50, 31000);
    r.onCruiseSample(0.51, 31600, 800);
    EXPECT_EQ(marks(r), (std::vector<M>{{MarkKind::Toc, 0.20, true}, {MarkKind::Tod, 0.80, false}}));
    r.onCruiseSample(0.52, 32000, 800);
    EXPECT_EQ(marks(r), (std::vector<M>{{MarkKind::Toc, 0.20, true}, {MarkKind::Step, 0.50, true},
                                        {MarkKind::Tod, 0.80, false}}));
}

TEST(RouteMarks, UnflownStepDropsAtDescent) {
    RouteMarks r(0.20, {0.50}, 0.80);
    r.onPhase("cruise", 0.20, 32000);
    level(r, 0.21, 0.80, 32000);
    r.onPhase("descent", 0.81, 32000);
    EXPECT_EQ(marks(r), (std::vector<M>{{MarkKind::Toc, 0.20, true}, {MarkKind::Tod, 0.81, true}}));
}

// Review Focus 1: no plan draws nothing, never a tick at share 0; a flown TOC still shows.
TEST(RouteMarks, NoPlanNoTicks) {
    RouteMarks r(std::nullopt, {}, std::nullopt);
    EXPECT_TRUE(r.marks().empty());
    r.onPhase("cruise", 0.30, 35000);
    EXPECT_EQ(marks(r), (std::vector<M>{{MarkKind::Toc, 0.30, true}}));
}

// Flight 12's replay: cruise began at about 31,000 ft, short of FL320. Levelling off there isn't a step climb.
TEST(RouteMarks, CruiseBelowTheLevelIsNotAStep) {
    RouteMarks r(0.20, {}, 0.80);
    r.onPhase("cruise", 0.13, 31040);
    for (int i = 1; i <= 6; ++i) r.onCruiseSample(0.13 + i * 0.001, 31040 + i * 160, 1000);
    level(r, 0.14, 0.60, 32000);
    EXPECT_EQ(marks(r), (std::vector<M>{{MarkKind::Toc, 0.13, true}, {MarkKind::Tod, 0.80, false}}));
    r.onCruiseSample(0.61, 33000, 1000);  // a real step from FL320 later
    EXPECT_EQ(marks(r).size(), 3u);
}
