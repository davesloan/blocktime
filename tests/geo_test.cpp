// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cmath>

#include <gtest/gtest.h>

#include "geo.h"

using namespace blocktime;

TEST(Geo, ZeroForSamePoint) {
    EXPECT_EQ(distanceMeters(32.7336, -117.1897, 32.7336, -117.1897), 0.0);
}

TEST(Geo, ThousandthDegreeLatitudeIsAbout111m) {
    EXPECT_NEAR(distanceMeters(32.733, -117.19, 32.734, -117.19), 111.2, 0.5);
}

TEST(Geo, LongitudeShrinksWithLatitude) {
    EXPECT_NEAR(distanceMeters(60.0, 10.0, 60.0, 10.001), 55.6, 0.5);
}

TEST(Geo, InitialCourse) {  // D-307: a journey leg's parity
    EXPECT_NEAR(initialCourseDeg(42.3643, -71.0052, 53.4213, -6.2701), 52, 1);   // KBOS → EIDW
    EXPECT_NEAR(initialCourseDeg(53.4213, -6.2701, 42.3643, -71.0052), 282.5, 1);  // EIDW → KBOS
    EXPECT_NEAR(initialCourseDeg(10, 20, 30, 20), 0, 1e-9);
    EXPECT_NEAR(initialCourseDeg(30, 20, 10, 20), 180, 1e-9);
    const double west = initialCourseDeg(0, 10, 0, 0);
    EXPECT_NEAR(west, 270, 1e-9);
    EXPECT_GE(west, 0);
}

TEST(Geo, GreatCircleEnds) {  // D-317: the journey maps' lines
    const auto points = greatCirclePoints(32.73, -117.19, 40.64, -73.78, 10);
    ASSERT_EQ(points.size(), 11u);
    EXPECT_NEAR(points.front().lat, 32.73, 1e-9);
    EXPECT_NEAR(points.front().lon, -117.19, 1e-9);
    EXPECT_NEAR(points.back().lat, 40.64, 1e-9);
    EXPECT_NEAR(points.back().lon, -73.78, 1e-9);
}

TEST(Geo, GreatCircleIsOnTheCircle) {
    const double whole = distanceMeters(32.73, -117.19, 40.64, -73.78);
    for (const LatLon& p : greatCirclePoints(32.73, -117.19, 40.64, -73.78, 10)) {
        EXPECT_NEAR(distanceMeters(32.73, -117.19, p.lat, p.lon) + distanceMeters(p.lat, p.lon, 40.64, -73.78), whole,
                    1.0);
    }
}

TEST(Geo, GreatCircleCrossesAntimeridian) {  // RJTT → PHNL
    const auto points = greatCirclePoints(35.55, 139.78, 21.32, -157.92, 20);
    ASSERT_EQ(points.size(), 21u);
    int crossings = 0;
    for (std::size_t i = 0; i < points.size(); ++i) {
        EXPECT_GE(points[i].lon, -180.0);
        EXPECT_LE(points[i].lon, 180.0);
        if (i == 0) continue;
        const double step = std::abs(points[i].lon - points[i - 1].lon);
        if (step > 340) {
            ++crossings;
        } else {
            EXPECT_LE(step, 20.0) << i;
        }
    }
    EXPECT_EQ(crossings, 1);
}
