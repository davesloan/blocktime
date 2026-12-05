// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Flight Board's rows (docs/rotations.md "The Flight Board", D-340) on West Coast Hops, read from what milestone
// 21's engine stored. Instants come from the database, not hard-coded: the engine rolls its timelines.

#include <string>

#include <gtest/gtest.h>

#include "board_estimates.h"
#include "catalog.h"
#include "flight_board.h"
#include "geo.h"
#include "local_time.h"
#include "rates.h"
#include "rotation_config.h"
#include "rotation_engine.h"
#include "rotation_facts.h"
#include "rotation_fixture.h"
#include "rotation_store.h"

using namespace blocktime;
using namespace std::chrono;

namespace {

class FlightBoardTest : public test::RotationFixture {
protected:
    void SetUp() override {
        RotationFixture::SetUp();
        if (::testing::Test::HasFatalFailure()) return;
        if (withPlans_) addPlans();
    }

    // A flight plan at FL350 for every journey flight.
    void addPlans() {
        ASSERT_TRUE(db_.exec(
            "INSERT INTO flight_plan (flight_id, request_id, generated_at, imported_at, route, origin_runway,"
            " destination_runway, cruise_altitude_ft, est_block_s, ramp_fuel_lb, enroute_burn_lb,"
            " est_landing_weight_lb, origin_transition_altitude_ft, destination_transition_level_ft, ofp_json)"
            " SELECT flight_id, 'r' || flight_id, '2026-11-01T00:00:00Z', '2026-11-01T00:00:00Z', 'DCT', '1', '2',"
            " 35000, 6300, 20000, 15000, 120000, 18000, 18000, '{}' FROM journey_leg_flight"));
    }

    void assign(std::int64_t ship = 3, const char* now = "2026-12-04T10:00:00Z") {
        std::string error;
        ASSERT_TRUE(assignShip(db_, journeyId_, ship, now, &error)) << error;
    }
    void advance(sys_seconds to) {
        RotationEngine e(db_, catalog_);
        std::string error;
        ASSERT_TRUE(e.advanceTo(to, rates_, config_, &error).has_value()) << error;
    }
    // Advances a minute at a time until `sql` counts at least one row (at most two days).
    sys_seconds advanceUntil(const std::string& sql, sys_seconds from) {
        for (auto t = from; t < from + hours(48); t += minutes(1)) {
            advance(t);
            if (count(sql) > 0) return t;
        }
        ADD_FAILURE() << "never: " << sql;
        return from;
    }
    sys_seconds instant(const std::string& sql) {
        db::Statement q(db_, sql);
        EXPECT_TRUE(q.next()) << sql;
        return parseInstant(q.text(0)).value_or(sys_seconds{});
    }
    std::string clock(sys_seconds t) { return localClock(formatInstant(t), zone_); }
    FlightBoard board(sys_seconds now) { return flightBoard(db_, catalog_, "CCR", now, config_.onTimeMin, zone_); }

    // The first leg of the ship's day, once departed.
    sys_seconds firstLeg(const char* column) {
        return instant(std::string("SELECT b.") + column + " FROM background_leg b JOIN scheduled_leg s"
                       " USING (scheduled_leg_id) ORDER BY s.scheduled_out_at LIMIT 1");
    }
    sys_seconds phaseOfFirstLeg(const char* phase) {
        return instant(std::string("SELECT p.started_at FROM background_leg_phase p WHERE p.phase = '") + phase +
                       "' AND p.scheduled_leg_id = (SELECT s.scheduled_leg_id FROM background_leg b JOIN scheduled_leg"
                       " s USING (scheduled_leg_id) ORDER BY s.scheduled_out_at LIMIT 1)");
    }
    sys_seconds departFirstLeg() {
        assign();
        return advanceUntil("SELECT COUNT(*) FROM background_leg", at("2026-12-04T10:00:00Z"));
    }
    // The day's scheduled leg `seq` (1-based).
    sys_seconds scheduled(int seq, const char* column) {
        return instant(std::string("SELECT ") + column + " FROM scheduled_leg WHERE day_seq = " + std::to_string(seq) +
                       " AND ship_day_id = (SELECT MAX(ship_day_id) FROM ship_day)");
    }

    bool withPlans_ = true;
    const time_zone* zone_ = locate_zone("America/Denver");
    Catalog catalog_ = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    Rates rates_ = loadRates(BLOCKTIME_SOURCE_DIR "/config/rates.yaml", nullptr).value();
    RotationConfig config_ = readRotationConfig(BLOCKTIME_SOURCE_DIR "/config/rotations.yaml", nullptr).value();
};

class FlightBoardNoPlanTest : public FlightBoardTest {
protected:
    FlightBoardNoPlanTest() { withPlans_ = false; }
};

TEST_F(FlightBoardTest, EmptyAirline) {
    const FlightBoard b = board(at("2026-12-04T10:00:00Z"));
    EXPECT_TRUE(b.now.empty());
    EXPECT_TRUE(b.later.empty());
    EXPECT_TRUE(b.earlier.empty());
    EXPECT_TRUE(b.planes.empty());
    EXPECT_TRUE(b.airports.empty());
}

TEST_F(FlightBoardTest, PushbackFirstLeg) {
    departFirstLeg();
    const auto t = firstLeg("block_out_at") + seconds(30);
    advance(t);
    const FlightBoard b = board(t);
    ASSERT_EQ(b.now.size(), 1u);
    const FlightBoardRow& r = b.now[0];
    EXPECT_EQ(r.key, "ship:3");
    EXPECT_EQ(r.airplaneId, 3);
    EXPECT_EQ(r.journeyId, journeyId_);
    const std::array<std::string, kBoardColumns> cells{
        "3", "CCR 1300", "KSLC", "KPHX", "PHX", clock(scheduled(1, "scheduled_out_at")),
        clock(scheduled(1, "scheduled_in_at")), "PUSHBACK", clock(firstLeg("block_in_at"))};
    EXPECT_EQ(r.cells, cells);
    EXPECT_EQ(r.timeTone, BoardTone::OnTime);
    EXPECT_EQ(r.rotation, "West Coast Hops");
    EXPECT_EQ(r.layout, "737-800 Premium");

    ASSERT_EQ(b.later.size(), 5u);
    db::Statement q(db_, "SELECT scheduled_leg_id FROM scheduled_leg WHERE day_seq > 1 ORDER BY scheduled_out_at");
    for (const FlightBoardRow& l : b.later) {
        ASSERT_TRUE(q.next());
        EXPECT_EQ(l.key, "leg:" + std::to_string(q.integer(0)));
        EXPECT_EQ(l.cells[kStatus], "ON TIME");
    }
    EXPECT_TRUE(b.earlier.empty());
}

TEST_F(FlightBoardTest, BoardingWindow) {
    departFirstLeg();
    const auto facts = rotationFacts(db_, catalog_, journeyId_);
    ASSERT_TRUE(facts.has_value());
    const RotationLeg& leg2 = facts->legs[1];
    // Leg 1 arrives within its slack, so leg 2's estimate is its schedule.
    ASSERT_LE(firstLeg("block_in_at") + seconds(leg2.groundBeforeS), scheduled(2, "scheduled_out_at"));
    const auto t = scheduled(2, "scheduled_out_at") -
                   seconds(static_cast<int>(leg2.measured.boarding.minutes * 60)) + minutes(1);
    advance(t);
    const FlightBoard b = board(t);
    ASSERT_EQ(b.now.size(), 1u);
    EXPECT_EQ(b.now[0].cells[kStatus], "BOARDING");
    EXPECT_EQ(b.now[0].cells[kFrom], "KPHX");
    EXPECT_EQ(b.now[0].cells[kTime], clock(scheduled(2, "scheduled_out_at")));
    EXPECT_EQ(b.later.size(), 4u);
}

TEST_F(FlightBoardTest, AirStatusesFollowPhases) {
    departFirstLeg();
    const std::pair<sys_seconds, const char*> moments[] = {{firstLeg("takeoff_at") + minutes(1), "CLIMB FL350"},
                                                           {phaseOfFirstLeg("cruise") + minutes(1), "CRUISE FL350"},
                                                           {phaseOfFirstLeg("descent") + minutes(1), "DESCENT"},
                                                           {phaseOfFirstLeg("taxi_in") + minutes(1), "TAXI IN"}};
    for (const auto& [t, status] : moments) {
        advance(t);
        const FlightBoard b = board(t);
        ASSERT_EQ(b.now.size(), 1u);
        EXPECT_EQ(b.now[0].cells[kStatus], status);
        EXPECT_EQ(b.now[0].cells[kTime], clock(firstLeg("block_in_at")));
        EXPECT_EQ(b.now[0].cells[kGate], "PHX");
        EXPECT_EQ(b.now[0].cells[kFrom], "KSLC");
    }
}

TEST_F(FlightBoardTest, DeboardingThenAtGate) {
    departFirstLeg();
    const auto in = firstLeg("block_in_at");
    advance(in + minutes(1));
    FlightBoard b = board(in + minutes(1));
    ASSERT_EQ(b.now.size(), 1u);
    EXPECT_EQ(b.now[0].cells[kStatus], "DEBOARDING");
    EXPECT_EQ(b.now[0].cells[kFrom], "KPHX");
    EXPECT_EQ(b.now[0].cells[kGate], "PHX");
    ASSERT_EQ(b.earlier.size(), 1u);
    EXPECT_EQ(b.earlier[0].cells[kStatus], "ARRIVED");
    EXPECT_EQ(b.earlier[0].cells[kTime], clock(in));
    EXPECT_EQ(b.earlier[0].timeTone, BoardTone::OnTime);
    EXPECT_EQ(b.earlier[0].statusTone, BoardTone::Dim);  // the mockup dims a plain ARRIVED
    EXPECT_EQ(b.earlierOnTime, 1);

    const auto facts = rotationFacts(db_, catalog_, journeyId_);
    const auto deboarding = seconds(static_cast<int>(facts->legs[1].measured.deboardingBefore.minutes * 60));
    advance(in + deboarding + minutes(1));
    b = board(in + deboarding + minutes(1));
    EXPECT_EQ(b.now[0].cells[kStatus], "AT GATE");
}

TEST_F(FlightBoardNoPlanTest, NoPlanNoLevel) {
    departFirstLeg();
    const auto t = firstLeg("takeoff_at") + minutes(1);
    advance(t);
    EXPECT_EQ(board(t).now.at(0).cells[kStatus], "CLIMB");
}

// Review: a level below FL180 in feet must fit STATUS's 12 tiles ("CRUISE 17,000 FT" was cut to "CRUISE 17,00").
TEST_F(FlightBoardTest, LowLevelFitsTheStatusTiles) {
    ASSERT_TRUE(db_.exec("UPDATE flight_plan SET cruise_altitude_ft = 17000"));
    departFirstLeg();
    const auto climb = firstLeg("takeoff_at") + minutes(1), cruise = phaseOfFirstLeg("cruise") + minutes(1);
    advance(climb);
    EXPECT_EQ(board(climb).now.at(0).cells[kStatus], "CLIMB 17000");
    advance(cruise);
    const std::string status = board(cruise).now.at(0).cells[kStatus];
    EXPECT_EQ(status, "CRUISE 17000");
    EXPECT_LE(status.size(), 12u);
}

TEST_F(FlightBoardTest, NightStopAfterLastLeg) {
    assign();
    advance(at("2026-12-05T08:00:00Z"));
    const FlightBoard b = board(at("2026-12-05T08:00:00Z"));
    ASSERT_EQ(b.now.size(), 1u);
    const std::array<std::string, kBoardColumns> cells{"3", "", "KOAK", "", "OAK", "", "", "NIGHT STOP", ""};
    EXPECT_EQ(b.now[0].cells, cells);
    EXPECT_TRUE(b.later.empty());
    EXPECT_EQ(b.earlier.size(), 6u);
}

TEST_F(FlightBoardTest, PausedShipParked) {
    departFirstLeg();
    advance(firstLeg("takeoff_at") + minutes(1));
    std::string error;
    ASSERT_TRUE(pauseShip(db_, 3, &error)) << error;
    const auto t = firstLeg("block_in_at") + minutes(1);
    advance(t);
    const FlightBoard b = board(t);
    ASSERT_EQ(b.now.size(), 1u);
    const std::array<std::string, kBoardColumns> cells{"3", "", "KPHX", "", "", "", "", "PAUSED", ""};
    EXPECT_EQ(b.now[0].cells, cells);
    EXPECT_TRUE(b.later.empty());
}

TEST_F(FlightBoardTest, LateArrivalIsAmber) {
    departFirstLeg();
    advance(firstLeg("block_in_at") + minutes(1));
    const auto lateIn = scheduled(1, "scheduled_in_at") + minutes(20);
    ASSERT_TRUE(db_.exec("UPDATE background_leg SET block_in_at = '" + formatInstant(lateIn) +
                         "' WHERE scheduled_leg_id = (SELECT scheduled_leg_id FROM scheduled_leg WHERE day_seq = 1"
                         " AND ship_day_id = (SELECT MAX(ship_day_id) FROM ship_day))"));
    const FlightBoard b = board(lateIn + minutes(1));
    ASSERT_EQ(b.earlier.size(), 1u);
    EXPECT_EQ(b.earlier[0].cells[kStatus], "ARRIVED LATE");
    EXPECT_EQ(b.earlier[0].statusTone, BoardTone::Late);
    EXPECT_EQ(b.earlier[0].timeTone, BoardTone::Late);
    EXPECT_EQ(b.earlierOnTime, 0);

    const auto facts = rotationFacts(db_, catalog_, journeyId_);
    const auto e = estimateLegs(lateIn, {{scheduled(2, "scheduled_out_at"), scheduled(2, "scheduled_in_at"),
                                          facts->legs[1].groundBeforeS}});
    ASSERT_EQ(b.now.size(), 1u);
    EXPECT_EQ(b.now[0].cells[kTime], clock(e[0].out));
    const bool late = e[0].out - scheduled(2, "scheduled_out_at") > minutes(config_.onTimeMin);
    EXPECT_EQ(b.now[0].timeTone, late ? BoardTone::Late : BoardTone::OnTime);
}

TEST_F(FlightBoardTest, PlanesInTheAirAndAtTheGate) {
    departFirstLeg();
    const auto takeoff = firstLeg("takeoff_at"), landing = firstLeg("landing_at");
    const auto mid = takeoff + (landing - takeoff) / 2;
    advance(mid);
    FlightBoard b = board(mid);
    ASSERT_EQ(b.planes.size(), 1u);
    EXPECT_EQ(b.planes[0].airplaneId, 3);
    EXPECT_EQ(b.planes[0].journeyId, journeyId_);
    EXPECT_TRUE(b.planes[0].airborne);
    EXPECT_GT(b.planes[0].lat, 33.4343);  // between KPHX
    EXPECT_LT(b.planes[0].lat, 40.7884);  // and KSLC
    EXPECT_EQ(b.planes[0].label, "CCR 1300 · " + b.now.at(0).cells[kStatus]);
    EXPECT_EQ(b.now[0].cells[kStatus], "CRUISE FL350");

    const auto t = firstLeg("block_in_at") + minutes(1);
    advance(t);
    b = board(t);
    ASSERT_EQ(b.planes.size(), 1u);
    EXPECT_FALSE(b.planes[0].airborne);
    EXPECT_DOUBLE_EQ(b.planes[0].lat, 33.4343);
    EXPECT_DOUBLE_EQ(b.planes[0].lon, -112.0116);
    EXPECT_NEAR(b.planes[0].headingDeg, initialCourseDeg(33.4343, -112.0116, 37.7213, -122.2208), 1);
    db::Statement n(db_, "SELECT flight_number FROM journey_leg WHERE seq = 2");
    ASSERT_TRUE(n.next());
    EXPECT_EQ(b.planes[0].label, "Ship 3 · CCR " + n.text(0) + " KPHX→KOAK");
    std::vector<std::string> icaos;
    for (const BoardAirport& a : b.airports) icaos.push_back(a.icao);
    EXPECT_EQ(icaos, (std::vector<std::string>{"KOAK", "KPDX", "KPHX", "KSLC"}));
}

}  // namespace
