// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where the Flight Board's planes sit (D-340 call 3): along the journey flight's stored track by share of distance,
// or along the great circle when it has none.

#include <gtest/gtest.h>

#include "board_map.h"
#include "test_airline.h"

using namespace blocktime;

namespace {

TEST(BoardMap, HalfwayAlongAStraightPath) {
    const PathPoint p = pointAlong({{0, 0}, {0, 10}}, 0.5);
    EXPECT_NEAR(p.at.lat, 0, 1e-6);
    EXPECT_NEAR(p.at.lon, 5, 1e-6);
    EXPECT_NEAR(p.headingDeg, 90, 0.5);
}

TEST(BoardMap, ShareByDistanceNotPoints) {
    const PathPoint p = pointAlong({{0, 0}, {0, 1}, {0, 10}}, 0.5);
    EXPECT_NEAR(p.at.lon, 5, 1e-6);
}

TEST(BoardMap, ClampsShare) {
    const std::vector<LatLon> path{{0, 0}, {0, 1}, {0, 10}};
    EXPECT_NEAR(pointAlong(path, -0.2).at.lon, 0, 1e-9);
    EXPECT_NEAR(pointAlong(path, 1.4).at.lon, 10, 1e-9);
}

TEST(BoardMap, CrossesTheDateLine) {
    const PathPoint p = pointAlong({{0, 179}, {0, -179}}, 0.25);
    EXPECT_NEAR(p.at.lon, 179.5, 1e-6);
    EXPECT_NEAR(p.headingDeg, 90, 0.5);
    EXPECT_NEAR(pointAlong({{0, 179}, {0, -179}}, 0.75).at.lon, -179.5, 1e-6);
}

TEST(BoardMap, GreatCircleWhenNoTrack) {
    db::Database db = db::Database::openInMemory();
    test::setUpTestAirline(db);
    const LatLon slc{40.7884, -111.9778}, phx{33.4343, -112.0116};
    const auto path = legPath(db, 999, slc, phx);
    ASSERT_EQ(path.size(), 65u);
    EXPECT_NEAR(path.front().lat, slc.lat, 1e-6);
    EXPECT_NEAR(path.back().lon, phx.lon, 1e-6);
}

TEST(BoardMap, StoredTrackWhenThere) {
    db::Database db = db::Database::openInMemory();
    test::setUpTestAirline(db);
    ASSERT_TRUE(db.exec(
        "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
        " planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at,"
        " block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb) SELECT '2026-11-20T16:00:00Z', 2,"
        " '1300', 'passenger', airport_id, airport_id, airport_id, 0, 4100, '2026-11-20T15:00:00Z',"
        " '2026-11-20T16:00:00Z', '2026-11-20T17:00:00Z', 0, 0, 0 FROM airport LIMIT 1;"
        "INSERT INTO flight_track VALUES (1, 1000, 30000);"
        "INSERT INTO flight_track_point VALUES (1, 0, 40, -112, 0), (1, 1, 39, -112, 30000), (1, 2, 38, -113, 0)"));
    const auto path = legPath(db, 1, {0, 0}, {1, 1});
    ASSERT_EQ(path.size(), 3u);
    EXPECT_DOUBLE_EQ(path[1].lat, 39);
    EXPECT_DOUBLE_EQ(path[2].lon, -113);
}

}  // namespace
