// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Flight Board's estimates down a ship's day (docs/rotations.md "The Flight Board", D-340 call 7).

#include <gtest/gtest.h>

#include "board_estimates.h"
#include "dates.h"

using namespace blocktime;
using namespace std::chrono;

namespace {

sys_seconds at(const char* text) { return parseInstant(text).value(); }

std::vector<EstimateIn> twoLegs() {
    return {{at("2026-12-04T10:50:00Z"), at("2026-12-04T12:35:00Z"), 40 * 60},
            {at("2026-12-04T13:15:00Z"), at("2026-12-04T15:00:00Z"), 40 * 60}};
}

TEST(BoardEstimates, OnScheduleStaysOnSchedule) {
    const auto e = estimateLegs(at("2026-12-04T10:00:00Z"), twoLegs());
    ASSERT_EQ(e.size(), 2u);
    EXPECT_EQ(e[0].out, at("2026-12-04T10:50:00Z"));
    EXPECT_EQ(e[0].in, at("2026-12-04T12:35:00Z"));
    EXPECT_EQ(e[1].out, at("2026-12-04T13:15:00Z"));
    EXPECT_EQ(e[1].in, at("2026-12-04T15:00:00Z"));
}

TEST(BoardEstimates, LateInboundCarriesThroughSlack) {
    const auto e = estimateLegs(at("2026-12-04T10:30:00Z"), twoLegs());
    ASSERT_EQ(e.size(), 2u);
    EXPECT_EQ(e[0].out, at("2026-12-04T11:10:00Z"));
    EXPECT_EQ(e[0].in, at("2026-12-04T12:55:00Z"));
    EXPECT_EQ(e[1].out, at("2026-12-04T13:35:00Z"));
    EXPECT_EQ(e[1].in, at("2026-12-04T15:20:00Z"));
}

TEST(BoardEstimates, AfterANightOnSchedule) {
    const auto e = estimateLegs(std::nullopt, twoLegs());
    ASSERT_EQ(e.size(), 2u);
    EXPECT_EQ(e[0].out, at("2026-12-04T10:50:00Z"));
}

}  // namespace
