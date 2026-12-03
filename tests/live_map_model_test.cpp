// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The redesigned Live's map (docs/dashboard-redesign.md, milestone 20, D-324): the route's dots and airports, the
// TOC/step/TOD ticks, the track flown in altitude bands and the airplane, on Dave's KSAN → KSJC plan.

#include <chrono>
#include <fstream>
#include <iterator>
#include <string>

#include <QCoreApplication>
#include <QDateTime>
#include <QGeoCoordinate>
#include <QTimeZone>
#include <QVariantMap>

#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include "dashboard_header.h"
#include "event_log.h"
#include "live_map_model.h"
#include "plan_brief.h"
#include "planned_flight.h"
#include "recorder_bridge.h"
#include "replay_planned_flight.h"
#include "simbrief.h"

using namespace blocktime;

namespace {

void qtApp() {
    static int argc = 1;
    static char name[] = "blocktime-qt-tests";
    static char* argv[] = {name, nullptr};
    if (!QCoreApplication::instance()) static QCoreApplication app(argc, argv);
}

std::string dataFile(const char* name) {
    std::ifstream in(std::string(BLOCKTIME_SOURCE_DIR "/tests/data/") + name, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

const char* kFlight = "2026-11-25T20:22:00.000Z";

// KSAN → KSJC with its navlog: TOC and TOD on the plan, FL400.
PlannedFlightView ksjcView() {
    PlannedFlightView v;
    v.airplaneId = 1;
    v.layoutName = "737-800 BBJ2 VIP";
    v.typeCode = "B737-BBJ2";
    v.origin = "KSAN";
    v.originCity = "San Diego";
    v.destination = "KSJC";
    v.destinationCity = "San Jose";
    v.flightNumber = "1231";
    nlohmann::json ofp = nlohmann::json::parse(dataFile("ofp-ksan-ksjc-brief.json"));
    ofp["navlog"] = nlohmann::json::parse(dataFile("ofp-ksan-ksjc-navlog.json"))["navlog"];
    v.planFixes = parsePlanFixes(ofp.dump());
    v.brief = parsePlanBrief(ofp.dump());
    v.route = {{32.7336, -117.19}};
    for (const auto& fix : v.planFixes) v.route.push_back(fix.at);
    v.route.push_back({37.3626, -121.929});
    SimbriefPlan p;
    p.cruiseAltitudeFt = 40000;
    p.estBlockS = 6276;
    v.plan = p;
    v.taxiOutS = 540;
    v.taxiInS = 120;
    return v;
}

struct MapRig {
    RecorderBridge b;
    std::chrono::system_clock::time_point now = *parseUtc(kFlight);
    ReplayPlannedFlight f;
    DashboardHeader h;
    LiveMapModel m;
    explicit MapRig(PlannedFlightView v) : f(std::move(v), b, kFlight), h(b, f, "XLY", "Soxxly"), m(b, h) {
        b.setClock([this] { return now; });
    }
    static QString iso(std::chrono::system_clock::time_point t) {
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count();
        return QDateTime::fromMSecsSinceEpoch(ms, QTimeZone::UTC).toString(Qt::ISODateWithMs);
    }
    void blockOut() {
        BlockOut out;
        out.flightId = kFlight;
        out.time = now;
        b.applyBlockEvent(out);
    }
    void blockIn() {
        BlockIn in;
        in.flightId = kFlight;
        in.time = now;
        b.applyBlockEvent(in);
    }
    void liftoff() { b.applyFlightEvent("liftoff", {{"time", iso(now)}, {"runway", "27"}}); }
    void phase(const char* code) { b.applyFlightEvent("phase_changed", {{"phase", code}, {"time", iso(now)}}); }
    void at(double lat, double lon, double altFt) {
        TelemetrySample s{};
        s.latitudeDeg = lat;
        s.longitudeDeg = lon;
        s.altitudeFt = altFt;
        s.indicatedAltitudeFt = altFt;
        s.indicatedAirspeedKt = 280;
        b.applySample(s);
        now += std::chrono::seconds(1);
    }
};

QGeoCoordinate coord(const QVariant& v) { return v.value<QGeoCoordinate>(); }

}  // namespace

TEST(LiveMapModel, RouteFromThePlan) {
    qtApp();
    const PlannedFlightView v = ksjcView();
    MapRig r(v);
    const QVariantList airports = r.m.airports();
    ASSERT_EQ(airports.size(), 2);
    EXPECT_EQ(airports[0].toMap()["code"].toString(), "KSAN");
    EXPECT_EQ(airports[1].toMap()["code"].toString(), "KSJC");
    ASSERT_EQ(r.m.fitPath().size(), static_cast<qsizetype>(v.route.size()));
    EXPECT_NEAR(coord(r.m.fitPath()[0]).latitude(), v.route[0].lat, 1e-9);
    // About 50, at least one step per route segment (D-324).
    EXPECT_GE(r.m.routeDots().size(), 45);
    EXPECT_LE(r.m.routeDots().size(), 55 + static_cast<qsizetype>(v.route.size()));
    EXPECT_FALSE(r.m.planeVisible());
    EXPECT_TRUE(r.m.runs().isEmpty());
}

TEST(LiveMapModel, TrackAndPlane) {
    qtApp();
    const PlannedFlightView v = ksjcView();
    MapRig r(v);
    int trackChanges = 0;
    QObject::connect(&r.m, &LiveMapModel::trackChanged, [&trackChanges] { ++trackChanges; });
    r.blockOut();
    r.liftoff();
    r.phase("cruise");
    int samples = 0;
    const PlanFix& a = v.planFixes[1];
    const PlanFix& c = v.planFixes[3];
    for (int i = 0; i <= 1000; ++i) {  // between two fixes, 0.1% at a time: closer than the track's spacing
        const double f = i / 1000.0;
        r.at(a.at.lat + f * (c.at.lat - a.at.lat), a.at.lon + f * (c.at.lon - a.at.lon), 40000);
        ++samples;
    }
    ASSERT_FALSE(r.m.runs().isEmpty());
    EXPECT_EQ(r.m.runs().last().toMap()["band"].toString(), "cruise");
    EXPECT_TRUE(r.m.planeVisible());
    EXPECT_NEAR(r.m.plane().latitude(), c.at.lat, 1e-9);
    EXPECT_NEAR(r.m.plane().longitude(), c.at.lon, 1e-9);
    EXPECT_LT(trackChanges, samples);
}

TEST(LiveMapModel, PlaneAtRealPositionOffRoute) {
    qtApp();
    const PlannedFlightView v = ksjcView();
    MapRig r(v);
    r.blockOut();
    r.liftoff();
    const PlanFix& fix = v.planFixes[2];
    r.at(fix.at.lat + 0.3, fix.at.lon - 0.3, 30000);  // about 20 nm off the route: vectors
    EXPECT_NEAR(r.m.plane().latitude(), fix.at.lat + 0.3, 1e-9);
    EXPECT_NEAR(r.m.plane().longitude(), fix.at.lon - 0.3, 1e-9);
}

TEST(LiveMapModel, TicksFromTheMarks) {
    qtApp();
    const PlannedFlightView v = ksjcView();
    MapRig r(v);
    QVariantList ticks = r.m.ticks();
    ASSERT_EQ(ticks.size(), 2);
    EXPECT_EQ(ticks[0].toMap()["label"].toString(), "TOC");
    EXPECT_EQ(ticks[1].toMap()["label"].toString(), "TOD");
    EXPECT_FALSE(ticks[0].toMap()["reached"].toBool());
    EXPECT_TRUE(coord(ticks[0].toMap()["coordinate"]).isValid());
    r.blockOut();
    r.liftoff();
    r.at(v.planFixes[2].at.lat, v.planFixes[2].at.lon, 40000);
    r.phase("cruise");
    ticks = r.m.ticks();
    ASSERT_EQ(ticks.size(), 2);
    EXPECT_TRUE(ticks[0].toMap()["reached"].toBool());
    EXPECT_FALSE(ticks[1].toMap()["reached"].toBool());
}

TEST(LiveMapModel, NextFlightStartsOver) {
    qtApp();
    const PlannedFlightView v = ksjcView();
    MapRig r(v);
    r.blockOut();
    r.liftoff();
    r.at(v.planFixes[2].at.lat, v.planFixes[2].at.lon, 40000);
    r.blockIn();
    EXPECT_TRUE(r.m.planeVisible());  // after block in, at the destination
    EXPECT_NEAR(r.m.plane().latitude(), v.route.back().lat, 1e-9);
    ASSERT_FALSE(r.m.runs().isEmpty());
    // An interruption: the attempt's track and airplane go.
    r.blockOut();
    r.liftoff();
    r.at(v.planFixes[2].at.lat, v.planFixes[2].at.lon, 40000);
    FlightInterrupted stop;
    stop.flightId = kFlight;
    stop.reason = "sim_stopped";
    r.b.applyBlockEvent(stop);
    EXPECT_TRUE(r.m.runs().isEmpty());
    EXPECT_FALSE(r.m.planeVisible());
}

// The same airframe flies again before the summary changes the flight: the new block out starts the map over.
TEST(LiveMapModel, NextBlockOutStartsOver) {
    qtApp();
    const PlannedFlightView v = ksjcView();
    MapRig r(v);
    r.blockOut();
    r.liftoff();
    r.at(v.planFixes[2].at.lat, v.planFixes[2].at.lon, 40000);
    r.blockIn();
    ASSERT_FALSE(r.m.runs().isEmpty());
    r.now += std::chrono::hours(1);
    r.blockOut();
    EXPECT_TRUE(r.m.runs().isEmpty());
    EXPECT_FALSE(r.m.planeVisible());
    EXPECT_EQ(r.m.ticks().size(), 2);
}
