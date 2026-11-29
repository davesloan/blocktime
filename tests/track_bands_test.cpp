// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The summary map's track in altitude colours (D-263): bands by share of the flight's highest altitude.

#include <vector>

#include <gtest/gtest.h>

#include "track_bands.h"

using namespace blocktime;

namespace {

std::vector<TrackPoint> track(const std::vector<double>& altitudes) {
    std::vector<TrackPoint> out;
    double lon = 0;
    for (double a : altitudes) out.push_back({45.0, lon += 0.1, a});
    return out;
}

std::vector<double> alts(const TrackRun& r) {
    std::vector<double> out;
    for (const auto& p : r.points) out.push_back(p.altFt);
    return out;
}

}  // namespace

TEST(TrackBands, SplitsByShareOfHighest) {
    const auto runs = altitudeRuns(track({0, 2000, 15000, 38000, 40000, 15000, 0}));
    ASSERT_EQ(runs.size(), 5u);
    EXPECT_EQ(runs[0].band, AltitudeBand::Ground);
    EXPECT_EQ(alts(runs[0]), (std::vector<double>{0, 2000}));
    EXPECT_EQ(runs[1].band, AltitudeBand::Low);
    EXPECT_EQ(alts(runs[1]), (std::vector<double>{2000, 15000}));
    EXPECT_EQ(runs[2].band, AltitudeBand::Cruise);
    EXPECT_EQ(alts(runs[2]), (std::vector<double>{15000, 38000, 40000}));
    EXPECT_EQ(runs[3].band, AltitudeBand::Low);
    EXPECT_EQ(alts(runs[3]), (std::vector<double>{40000, 15000}));
    EXPECT_EQ(runs[4].band, AltitudeBand::Ground);
    EXPECT_EQ(alts(runs[4]), (std::vector<double>{15000, 0}));
}

TEST(TrackBands, MiddleBand) {
    const auto runs = altitudeRuns(track({0, 0, 20000, 30000, 40000}));
    ASSERT_EQ(runs.size(), 3u);
    EXPECT_EQ(runs[1].band, AltitudeBand::Middle);
    EXPECT_EQ(bandName(AltitudeBand::Middle), "middle");
    EXPECT_EQ(bandName(AltitudeBand::Cruise), "cruise");
}

TEST(TrackBands, EmptyTrack) { EXPECT_TRUE(altitudeRuns({}).empty()); }

TEST(TrackBands, FlatZeroIsGround) {
    const auto runs = altitudeRuns(track({0, 0, 0}));
    ASSERT_EQ(runs.size(), 1u);
    EXPECT_EQ(runs[0].band, AltitudeBand::Ground);
    EXPECT_EQ(runs[0].points.size(), 3u);
}

// A lone first point (the block out, on the ground) can't be drawn on its own: it starts the next run instead.
TEST(TrackBands, ALoneFirstPointStartsTheNextRun) {
    const auto runs = altitudeRuns(track({0, 3000, 3000, 0}));
    ASSERT_EQ(runs.size(), 2u);
    EXPECT_EQ(runs[0].band, AltitudeBand::Cruise);
    EXPECT_EQ(alts(runs[0]), (std::vector<double>{0, 3000, 3000}));
    EXPECT_EQ(runs[1].band, AltitudeBand::Ground);
    EXPECT_EQ(alts(runs[1]), (std::vector<double>{3000, 0}));
}
