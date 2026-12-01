// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "flight_track.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "flight_events.h"
#include "geo.h"
#include "log_fixture.h"
#include "sqlite_db.h"
#include "test_airline.h"
#include "track_bands.h"

namespace blocktime {
namespace {

constexpr double kEarthM = 6371000.0;
constexpr double kDegPerM = 180.0 / (std::numbers::pi * kEarthM);  // degrees of latitude per metre

// n points evenly from one position to another, at one altitude.
std::vector<TrackPoint> line(int n, double fromLat, double fromLon, double toLat, double toLon, double altFt = 0) {
    std::vector<TrackPoint> p;
    for (int i = 0; i < n; ++i) {
        const double t = n == 1 ? 0 : static_cast<double>(i) / (n - 1);
        p.push_back({fromLat + (toLat - fromLat) * t, fromLon + (toLon - fromLon) * t, altFt});
    }
    return p;
}

// A line due north of length lengthM, every other point pushed east by offsetM.
std::vector<TrackPoint> wobble(int n, double lengthM, double offsetM) {
    std::vector<TrackPoint> p = line(n, 0, 0, lengthM * kDegPerM, 0);
    for (std::size_t i = 1; i + 1 < p.size(); i += 2) p[i].lon += offsetM * kDegPerM;
    return p;
}

// Distance in metres from p to the segment a–b, in a flat projection around the segment.
double toSegmentM(const TrackPoint& p, const TrackPoint& a, const TrackPoint& b) {
    const double k = std::cos((a.lat + b.lat) / 2 * std::numbers::pi / 180) / kDegPerM;
    const double ax = a.lon * k, ay = a.lat / kDegPerM, bx = b.lon * k, by = b.lat / kDegPerM;
    const double px = p.lon * k, py = p.lat / kDegPerM;
    const double dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    const double t = len2 == 0 ? 0 : std::clamp(((px - ax) * dx + (py - ay) * dy) / len2, 0.0, 1.0);
    return std::hypot(px - (ax + t * dx), py - (ay + t * dy));
}

double toPolylineM(const TrackPoint& p, const std::vector<TrackPoint>& poly) {
    double best = 1e18;
    for (std::size_t i = 1; i < poly.size(); ++i) best = std::min(best, toSegmentM(p, poly[i - 1], poly[i]));
    return best;
}

LogLine logLine(const std::string& type, nlohmann::json data) { return {{}, type, std::move(data)}; }
LogLine tel(double lat, double lon, double alt) {
    return logLine("telemetry", {{"lat", lat}, {"lon", lon}, {"alt_ft", alt}});
}
LogLine blockOut(const std::string& id, double lat, double lon) {
    return logLine("block_out", {{"flight_id", id}, {"lat", lat}, {"lon", lon}});
}
LogLine blockIn(const std::string& id, double lat, double lon) {
    return logLine("block_in", {{"flight_id", id}, {"lat", lat}, {"lon", lon}});
}

TEST(FlightTrack, StraightLineKeepsEnds) {
    const auto p = line(1000, 32.7, -117.2, 33.1, -117.2, 5000);
    const auto t = thinTrack(p);
    ASSERT_EQ(t.size(), 2u);
    EXPECT_EQ(t.front().lat, p.front().lat);
    EXPECT_EQ(t.back().lat, p.back().lat);
}

TEST(FlightTrack, CornerKept) {
    auto p = line(500, 0, 0, 1000 * kDegPerM, 0);
    const auto leg = line(500, 1000 * kDegPerM, 0, 1000 * kDegPerM, 1000 * kDegPerM);
    p.insert(p.end(), leg.begin() + 1, leg.end());
    const auto t = thinTrack(p);
    ASSERT_EQ(t.size(), 3u);
    EXPECT_DOUBLE_EQ(t[1].lat, 1000 * kDegPerM);
    EXPECT_DOUBLE_EQ(t[1].lon, 0);
}

TEST(FlightTrack, SmallWobbleDropped) { EXPECT_EQ(thinTrack(wobble(201, 2000, 4)).size(), 2u); }

TEST(FlightTrack, LargeWobbleKept) {
    const auto p = wobble(201, 2000, 30);
    EXPECT_EQ(thinTrack(p).size(), p.size());
}

TEST(FlightTrack, BandChangesKept) {
    std::vector<TrackPoint> p = line(2000, 32.7, -117.2, 32.7 + 100000 * kDegPerM, -117.2);
    for (std::size_t i = 0; i < p.size(); ++i) p[i].altFt = 35000.0 * static_cast<double>(i) / (p.size() - 1);
    const auto raw = altitudeRuns(p);
    const auto thin = altitudeRuns(thinTrack(p));
    ASSERT_EQ(thin.size(), raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i) {
        EXPECT_EQ(thin[i].band, raw[i].band) << i;
        EXPECT_EQ(thin[i].points.front().lat, raw[i].points.front().lat) << i;
        EXPECT_EQ(thin[i].points.front().lon, raw[i].points.front().lon) << i;
    }
}

TEST(FlightTrack, HighestPointKept) {
    // The bands are shares of the highest point: dropping it would recolour the whole line.
    std::vector<TrackPoint> p = line(1000, 0, 0, 50000 * kDegPerM, 0, 30000);
    p[700].altFt = 36000;
    const auto t = thinTrack(p);
    EXPECT_TRUE(std::any_of(t.begin(), t.end(), [](const TrackPoint& q) { return q.altFt == 36000; }));
}

TEST(FlightTrack, CapRaisesTolerance) {
    const auto p = wobble(4001, 40000, 50);  // every point kept at 10 m: over the cap
    const auto t = thinTrack(p);
    EXPECT_LE(t.size(), kMaxTrackPoints);
    EXPECT_GE(t.size(), 2u);
    EXPECT_EQ(t.front().lat, p.front().lat);
    EXPECT_EQ(t.back().lat, p.back().lat);
}

TEST(FlightTrack, TwoPointsStayTwo) { EXPECT_EQ(thinTrack(line(2, 0, 0, 0.01, 0)).size(), 2u); }

TEST(FlightTrack, StationaryCollapses) {
    const std::vector<TrackPoint> p(500, TrackPoint{47.5, -122.3, 0});
    EXPECT_EQ(thinTrack(p).size(), 2u);
}

TEST(FlightTrack, EveryRawPointWithinTolerance) {
    const std::string id = "2026-11-25T18:43:04.053Z";
    const auto flown = readFlownTrack(loadFlightLines(test::fixtureLog(test::kKsanKsjcDir), id), id);
    ASSERT_TRUE(flown.has_value());
    const auto t = thinTrack(flown->points);
    EXPECT_LT(t.size(), flown->points.size() / 2);
    for (const TrackPoint& p : flown->points) EXPECT_LE(toPolylineM(p, t), kTrackToleranceM + 0.5);
}

TEST(FlightTrack, ReadsOnlyThisFlight) {
    const std::vector<LogLine> lines{tel(10, 10, 100),     blockOut("A", 11, 11), tel(12, 12, 1000),
                                     blockIn("A", 13, 13), tel(14, 14, 0),        blockOut("B", 20, 20),
                                     tel(21, 21, 5000),    tel(22, 22, 6000),     blockIn("B", 23, 23),
                                     tel(30, 30, 9000)};
    const auto t = readFlownTrack(lines, "B");
    ASSERT_TRUE(t.has_value());
    ASSERT_EQ(t->points.size(), 4u);
    EXPECT_EQ(t->points.front().lat, 20);
    EXPECT_EQ(t->points.front().altFt, 0);
    EXPECT_EQ(t->points[1].lat, 21);
    EXPECT_EQ(t->points.back().lat, 23);
    EXPECT_EQ(t->points.back().altFt, 0);
    EXPECT_EQ(t->maxAltFt, 6000);
}

TEST(FlightTrack, DistanceAndMaxAltitude) {
    const double d = 1000 * kDegPerM;
    const std::vector<LogLine> lines{blockOut("A", 0, 0), tel(d, 0, 3000), tel(2 * d, 0, 7000), tel(3 * d, 0, 2000),
                                     blockIn("A", 4 * d, 0)};
    const auto t = readFlownTrack(lines, "A");
    ASSERT_TRUE(t.has_value());
    EXPECT_NEAR(t->distanceM, 4000, 1);
    EXPECT_EQ(t->maxAltFt, 7000);
}

TEST(FlightTrack, NoBlockOutIsNone) {
    const std::vector<LogLine> lines{tel(1, 1, 0), blockOut("A", 1, 1), blockIn("A", 2, 2)};
    EXPECT_FALSE(readFlownTrack(lines, "B").has_value());
}

}  // namespace
}  // namespace blocktime

namespace blocktime {
namespace {

// A settled flight to hang a track on: N738BT's flight from KBFI to KSAN, written straight into the tables.
std::int64_t settledFlight(db::Database& db, const std::string& logFlightId) {
    std::string error;
    EXPECT_TRUE(db.exec(
        "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
        "  planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at,"
        "  block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb)"
        " SELECT '" + logFlightId + "', airplane_id, '9', 'passenger', o.airport_id, d.airport_id, d.airport_id, 0, 4100,"
        "  '2026-11-23T10:00:00Z', '2026-11-23T11:00:00Z', '2026-11-23T13:00:00Z', 20000, 20000, 9000"
        " FROM airplane, airport o, airport d WHERE registration = 'N738BT' AND o.icao_code = 'KBFI'"
        "  AND d.icao_code = 'KSAN'", &error)) << error;
    return db.lastInsertRowId();
}

TEST(FlightTrackStore, WriteThenRead) {
    db::Database db = test::testAirline();
    const auto flightId = settledFlight(db, "2026-11-23T11:00:00.000Z");
    FlownTrack t;
    t.points = line(1000, 47.53, -122.30, 32.73, -117.19, 0);
    t.points[500].altFt = 35000.4;
    t.distanceM = 1234567.6;
    t.maxAltFt = 35000.4;
    std::string error;
    ASSERT_TRUE(writeFlightTrack(db, flightId, t, &error)) << error;
    const auto stored = readFlightTrack(db, "2026-11-23T11:00:00.000Z");
    ASSERT_TRUE(stored.has_value());
    EXPECT_EQ(stored->points.size(), thinTrack(t.points).size());
    EXPECT_TRUE(std::any_of(stored->points.begin(), stored->points.end(),
                            [](const TrackPoint& p) { return p.altFt == 35000; }));  // rounded
    EXPECT_EQ(stored->distanceM, 1234568);
    EXPECT_EQ(stored->maxAltFt, 35000);
    EXPECT_DOUBLE_EQ(stored->points.front().lat, 47.53);
    EXPECT_DOUBLE_EQ(stored->points.back().lon, -117.19);
}

TEST(FlightTrackStore, ReadWithoutRowIsNone) {
    db::Database db = test::testAirline();
    settledFlight(db, "2026-11-23T11:00:00.000Z");
    EXPECT_FALSE(readFlightTrack(db, "2026-11-23T11:00:00.000Z").has_value());
    EXPECT_FALSE(readFlightTrack(db, "no such flight").has_value());
}

}  // namespace
}  // namespace blocktime
