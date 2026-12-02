// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Settling a journey leg (milestone 19a, D-307): the link to its leg, a diversion's pause and the last leg's release,
// all in settleFlight's transaction.

#include <format>
#include <string>

#include <gtest/gtest.h>

#include "flight_draft.h"
#include "flight_settlement.h"
#include "journey_store.h"
#include "planned_flight.h"
#include "test_airline.h"

using namespace blocktime;

namespace {

constexpr double kSanLat = 32.7336, kSanLon = -117.19;  // KSAN
constexpr double kBfiLat = 47.53, kBfiLon = -122.302;   // KBFI
constexpr double kShtLat = 47.0, kShtLon = -120.0;      // KSHT, a diversion

// Ship 2 (737-800 Premium, at KBFI) on the test journey KBFI–KSAN–KBFI–KSAN–KBFI (leg 2 connecting).
class JourneySettle : public ::testing::Test {
protected:
    void SetUp() override { journey_ = test::createTestJourney(db_); }

    void start() {
        std::string error;
        ASSERT_TRUE(startJourney(db_, journey_, test::k738Ship, &error)) << error;
    }

    // Plans the ship's next leg through Continue Journey's path. Its planned flight id.
    std::int64_t planNextLeg() {
        std::string error;
        const FlightAirplane a = *loadFlightAirplane(db_, test::k738Ship);
        const auto leg = nextLegPlan(db_, a, &error);
        EXPECT_TRUE(leg.has_value()) << error;
        if (!leg) return 0;
        const FlightDraft d = FlightDraft::forJourneyLeg(a, Rates{}, *leg, checkDestination(db_, a, leg->destinationIcao));
        const auto id = createPlannedFlight(db_, d.toNew("2026-11-23T10:00:00Z", {}), &error);
        EXPECT_TRUE(id.has_value()) << error;
        return id.value_or(0);
    }

    // The planned flight flown on day `day` (unique log ids), parking at lat/lon.
    FlownFlight flown(int day, double lat, double lon) {
        FlownFlight f;
        f.logFlightId = std::format("2026-12-{:02}T10:30:05.120Z", day);
        f.blockOutAt = std::format("2026-12-{:02}T10:30:05Z", day);
        f.blockInAt = std::format("2026-12-{:02}T13:20:41Z", day);
        f.fuelOutLb = 20000;
        f.fuelInLb = 9400;
        f.inLat = lat;
        f.inLon = lon;
        f.blockS = 10236;
        return f;
    }

    // Plans and settles the next leg. The settled flight.
    SettledFlight flyNext(int day, double lat, double lon) {
        planNextLeg();
        const auto planned = currentPlannedFlight(db_);
        EXPECT_TRUE(planned.has_value());
        std::string error;
        const auto s = settleFlight(db_, *planned, flown(day, lat, lon), Rates{}, &error);
        EXPECT_TRUE(s.has_value()) << error;
        return s.value_or(SettledFlight{});
    }

    std::int64_t count(const std::string& sql) {
        db::Statement q(db_, sql);
        return q.next() ? q.integer(0) : -1;
    }

    std::string text(const std::string& sql) {
        db::Statement q(db_, sql);
        return q.next() ? q.text(0) : std::string("(none)");
    }

    std::string shipAt() {
        return text("SELECT p.icao_code FROM airplane a JOIN airport p ON p.airport_id = a.location_airport_id"
                    " WHERE a.airplane_id = 2");
    }

    db::Database db_ = test::testAirline();
    std::int64_t journey_ = 0;
};

}  // namespace

TEST_F(JourneySettle, LegLinked) {
    start();
    const SettledFlight s = flyNext(2, kSanLat, kSanLon);
    EXPECT_EQ(s.journeyNote, "Around the World: leg 1 of 4 flown.");
    const auto j = loadJourney(db_, journey_);
    ASSERT_TRUE(j->legs[0].flightId.has_value());
    EXPECT_EQ(*j->legs[0].flightId, count("SELECT flight_id FROM flight"));
    EXPECT_FALSE(j->legs[0].planned);
    EXPECT_EQ(j->state, JourneyState::Flying);
    EXPECT_EQ(j->nextLeg, std::optional<std::size_t>(1));
    EXPECT_EQ(count("SELECT COUNT(*) FROM planned_flight_journey_leg"), 0);
}

// Review Focus 1: settleIfFlown runs on every block event and at start; a second settle of the same flight links
// nothing.
TEST_F(JourneySettle, LinkWrittenOnce) {
    start();
    planNextLeg();
    const auto planned = currentPlannedFlight(db_);
    ASSERT_TRUE(planned.has_value());
    std::string error;
    ASSERT_TRUE(settleFlight(db_, *planned, flown(2, kSanLat, kSanLon), Rates{}, &error).has_value()) << error;
    EXPECT_FALSE(settleFlight(db_, *planned, flown(2, kSanLat, kSanLon), Rates{}, &error).has_value());
    EXPECT_EQ(count("SELECT COUNT(*) FROM journey_leg_flight"), 1);
    EXPECT_EQ(count("SELECT COUNT(*) FROM flight"), 1);
}

// Review Focus 3: started at leg 4's origin, the loop runs 4, 1, 2, 3 and the ship is released where it began.
TEST_F(JourneySettle, LastLegReleasesShip) {
    ASSERT_TRUE(db_.exec("UPDATE airplane SET location_airport_id = (SELECT airport_id FROM airport WHERE icao_code ="
                         " 'KSAN') WHERE airplane_id = 2"));
    start();
    EXPECT_EQ(loadJourney(db_, journey_)->nextLeg, std::optional<std::size_t>(3));
    EXPECT_EQ(flyNext(2, kBfiLat, kBfiLon).journeyNote, "Around the World: leg 4 of 4 flown.");
    flyNext(3, kSanLat, kSanLon);  // leg 1
    flyNext(4, kBfiLat, kBfiLon);  // leg 2, connecting
    const SettledFlight last = flyNext(5, kSanLat, kSanLon);  // leg 3
    EXPECT_EQ(last.journeyNote, "Around the World is complete.");
    const auto j = loadJourney(db_, journey_);
    EXPECT_EQ(j->state, JourneyState::Complete);
    EXPECT_FALSE(j->airplaneId.has_value());
    EXPECT_EQ(j->legsFlown(), 4);
    EXPECT_EQ(shipAt(), "KSAN");
    EXPECT_FALSE(journeyOfAirplane(db_, test::k738Ship).has_value());
}

TEST_F(JourneySettle, DiversionPauses) {
    start();
    flyNext(2, kSanLat, kSanLon);  // leg 1
    flyNext(3, kBfiLat, kBfiLon);  // leg 2
    const SettledFlight s = flyNext(4, kShtLat, kShtLon);  // leg 3, KBFI–KSAN, diverted to KSHT
    EXPECT_TRUE(s.diverted);
    EXPECT_EQ(s.journeyNote,
              "Around the World is paused: the flight diverted to KSHT. Fly a 737-800 Premium to KBFI to resume.");
    const auto j = loadJourney(db_, journey_);
    EXPECT_FALSE(j->legs[2].flightId.has_value());
    EXPECT_EQ(j->state, JourneyState::Paused);
    EXPECT_EQ(j->nextLeg, std::optional<std::size_t>(2));
    EXPECT_EQ(shipAt(), "KSHT");
    EXPECT_EQ(count("SELECT COUNT(*) FROM flight"), 3) << "the diverted flight settles like any other";
}

// 19a's progress entry: a diversion on a connecting leg pauses at that leg; the ship stays where it landed.
TEST_F(JourneySettle, DiversionOnConnectingLegPauses) {
    start();
    flyNext(2, kSanLat, kSanLon);  // leg 1, KBFI–KSAN
    const SettledFlight s = flyNext(3, kShtLat, kShtLon);  // leg 2, KSAN–KBFI connecting, diverted to KSHT
    EXPECT_TRUE(s.diverted);
    EXPECT_EQ(s.journeyNote,
              "Around the World is paused: the flight diverted to KSHT. Fly a 737-800 Premium to KSAN to resume.");
    const auto j = loadJourney(db_, journey_);
    EXPECT_FALSE(j->legs[1].flightId.has_value());
    EXPECT_EQ(count("SELECT COUNT(*) FROM journey_leg_flight"), 1);
    EXPECT_EQ(j->state, JourneyState::Paused);
    EXPECT_EQ(j->nextLeg, std::optional<std::size_t>(1));
    EXPECT_TRUE(j->legs[1].connecting);
    EXPECT_FALSE(j->airplaneId.has_value());
    EXPECT_EQ(shipAt(), "KSHT");
}

TEST_F(JourneySettle, DiversionOnTheFirstLegStartsOver) {
    start();
    const SettledFlight s = flyNext(2, kShtLat, kShtLon);
    EXPECT_EQ(s.journeyNote,
              "Around the World is paused: the flight diverted to KSHT. Fly a 737-800 Premium to KBFI to resume.");
    const auto j = loadJourney(db_, journey_);
    EXPECT_EQ(j->state, JourneyState::Planned) << "nothing flown: it can start again at any chain's start";
    EXPECT_FALSE(j->airplaneId.has_value());
}

TEST_F(JourneySettle, FailureWritesNothing) {
    start();
    planNextLeg();
    const auto planned = currentPlannedFlight(db_);
    ASSERT_TRUE(planned.has_value());
    // The leg already has a flight (written under it in the test), so the link can't be written.
    const std::int64_t other = test::insertFlownFlight(db_, test::kBbjShip, "KBFI", "KSAN", "2026-11-30T10:00:00Z");
    ASSERT_TRUE(db_.exec(std::format("INSERT INTO journey_leg_flight VALUES ({}, {})", *planned->journeyLegId, other)));
    const auto ledgerBefore = count("SELECT COUNT(*) FROM ledger_line");
    std::string error;
    EXPECT_FALSE(settleFlight(db_, *planned, flown(2, kSanLat, kSanLon), Rates{}, &error).has_value());
    EXPECT_NE(error, "");
    EXPECT_EQ(count("SELECT COUNT(*) FROM flight"), 1);
    EXPECT_EQ(count("SELECT COUNT(*) FROM ledger_line"), ledgerBefore);
    EXPECT_EQ(count("SELECT COUNT(*) FROM planned_flight"), 1);
    EXPECT_EQ(shipAt(), "KBFI");
}
