// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The live map's data (docs/dashboard-redesign.md, milestone 20): the route's length, dots and places along it, and
// the track flown, thinned as it grows and split into altitude bands against the plan's cruise.

#include <cmath>
#include <vector>

#include <gtest/gtest.h>

#include "geo.h"
#include "live_track.h"

using namespace blocktime;

namespace {

const RoutePoint kKsan{32.73, -117.19};
const RoutePoint kKsjc{37.36, -121.93};
constexpr double kMetresPerNm = 1852.0;

double nmBetween(const RoutePoint& a, const RoutePoint& b) {
    return distanceMeters(a.lat, a.lon, b.lat, b.lon) / kMetresPerNm;
}

// A point `nm` east of (lat, lon) along the parallel (close enough for short steps).
RoutePoint east(double lat, double lon, double nm) {
    return {lat, lon + nm / (60.0 * std::cos(lat * 3.14159265358979 / 180.0))};
}

}  // namespace

TEST(RouteGeometry, Length) {
    EXPECT_NEAR(routeLengthNm({kKsan, kKsjc}), nmBetween(kKsan, kKsjc), 1.0);
    EXPECT_EQ(routeLengthNm({kKsan}), 0.0);
}

TEST(RouteGeometry, DotsWithoutAPlan) {
    const auto dots = routeDots({kKsan, kKsjc}, 150);
    ASSERT_GE(dots.size(), 149u);
    ASSERT_LE(dots.size(), 153u);
    EXPECT_NEAR(dots.front().lat, kKsan.lat, 1e-9);
    EXPECT_NEAR(dots.front().lon, kKsan.lon, 1e-9);
    EXPECT_NEAR(dots.back().lat, kKsjc.lat, 1e-9);
    EXPECT_NEAR(dots.back().lon, kKsjc.lon, 1e-9);
    const double spacing = nmBetween(dots[0], dots[1]);
    for (std::size_t i = 1; i < dots.size(); ++i) EXPECT_NEAR(nmBetween(dots[i - 1], dots[i]), spacing, spacing * 0.1);
}

TEST(RouteGeometry, DotsKeepShortSegments) {
    const RoutePoint a = east(40, -100, 0);
    const RoutePoint b = east(40, -100, 200);
    const RoutePoint c = east(40, -100, 201);  // a 1 nm segment
    const RoutePoint d = east(40, -100, 400);
    const auto dots = routeDots({a, b, c, d}, 150);
    int onShort = 0;
    for (const RoutePoint& p : dots) {
        if (p.lon >= b.lon - 1e-9 && p.lon <= c.lon + 1e-9) ++onShort;
    }
    EXPECT_GE(onShort, 2);
}

TEST(RouteGeometry, PlaceAtShare) {
    const std::vector<RoutePoint> route{kKsan, kKsjc};
    const RoutePlace start = placeAtShare(route, 0);
    EXPECT_NEAR(start.lat, kKsan.lat, 1e-9);
    EXPECT_NEAR(start.lon, kKsan.lon, 1e-9);
    EXPECT_NEAR(start.bearingDeg, 321.4, 2.0);
    const RoutePlace end = placeAtShare(route, 1);
    EXPECT_NEAR(end.lat, kKsjc.lat, 1e-9);
    EXPECT_NEAR(end.lon, kKsjc.lon, 1e-9);
    const RoutePlace mid = placeAtShare(route, 0.5);
    const auto circle = greatCirclePoints(kKsan.lat, kKsan.lon, kKsjc.lat, kKsjc.lon, 2);
    EXPECT_LT(nmBetween({mid.lat, mid.lon}, {circle[1].lat, circle[1].lon}), 0.5);
    const RoutePlace beyond = placeAtShare(route, 1.5);  // clamped
    EXPECT_NEAR(beyond.lat, kKsjc.lat, 1e-9);
}

TEST(LiveTrack, KeepsBySpacing) {
    LiveTrack t;
    t.reset(37000, 300);  // spacing 0.5 nm
    int kept = 0;
    for (int i = 0; i < 21; ++i) {
        const RoutePoint p = east(40, -100, 0.1 * i);
        const bool k = t.add(p.lat, p.lon, 37000);
        if (k) ++kept;
        EXPECT_EQ(k, i % 5 == 0) << "point " << i;
    }
    EXPECT_EQ(kept, 5);
    ASSERT_EQ(t.runs().size(), 1u);
    EXPECT_EQ(t.runs()[0].band, AltitudeBand::Cruise);
    EXPECT_EQ(t.runs()[0].points.size(), 5u);
}

TEST(LiveTrack, MinimumSpacingOnShortRoutes) {
    LiveTrack t;
    t.reset(37000, 30);  // 30 / 600 = 0.05 nm, below the 0.2 nm floor
    const RoutePoint a = east(40, -100, 0);
    const RoutePoint b = east(40, -100, 0.15);
    const RoutePoint c = east(40, -100, 0.25);
    EXPECT_TRUE(t.add(a.lat, a.lon, 37000));
    EXPECT_FALSE(t.add(b.lat, b.lon, 37000));
    EXPECT_TRUE(t.add(c.lat, c.lon, 37000));
}

TEST(LiveTrack, BandChangeAlwaysKept) {
    LiveTrack t;
    t.reset(37000, 300);
    const RoutePoint a = east(40, -100, 0);
    const RoutePoint b = east(40, -100, 0.01);
    const RoutePoint c = east(40, -100, 0.02);
    EXPECT_TRUE(t.add(a.lat, a.lon, 5000));    // Low (over 10% of 37,000)
    EXPECT_FALSE(t.add(b.lat, b.lon, 6000));   // still Low, too close
    EXPECT_TRUE(t.add(c.lat, c.lon, 15000));   // Middle: kept however close
    ASSERT_EQ(t.runs().size(), 2u);
    EXPECT_EQ(t.runs()[0].band, AltitudeBand::Low);
    EXPECT_EQ(t.runs()[1].band, AltitudeBand::Middle);
    ASSERT_EQ(t.runs()[1].points.size(), 2u);
    EXPECT_NEAR(t.runs()[1].points[0].lon, a.lon, 1e-12);  // starts at the previous run's last point
}

TEST(LiveTrack, BandsWithoutAPlan) {
    LiveTrack t;
    t.reset(0, 300);  // against 35,000 ft
    const RoutePoint a = east(40, -100, 0);
    const RoutePoint b = east(40, -100, 5);
    t.add(a.lat, a.lon, -20);
    t.add(b.lat, b.lon, 30000);
    ASSERT_EQ(t.runs().size(), 2u);
    EXPECT_EQ(t.runs()[0].band, AltitudeBand::Ground);
    EXPECT_EQ(t.runs()[1].band, AltitudeBand::Cruise);
}

TEST(LiveTrack, ResetStartsOver) {
    LiveTrack t;
    t.reset(37000, 300);
    t.add(40, -100, 37000);
    t.reset(37000, 300);
    EXPECT_TRUE(t.runs().empty());
}
