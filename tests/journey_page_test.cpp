// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey's page facts (milestone 19c, D-314): the flown legs' flights, the legs to fly at full load with their
// money preview, and the ships of the layout.

#include <algorithm>
#include <format>
#include <map>
#include <string>

#include <gtest/gtest.h>

#include "catalog.h"
#include "flight_draft.h"
#include "flight_settlement.h"
#include "journey_page.h"
#include "journey_store.h"
#include "planned_flight.h"
#include "pricing.h"
#include "test_airline.h"

using namespace blocktime;

namespace {

constexpr double kSanLat = 32.7336, kSanLon = -117.19;  // KSAN
constexpr double kBfiLat = 47.53, kBfiLon = -122.302;   // KBFI

std::map<std::string, int> byClass(const std::vector<CabinLoad>& cabins) {
    std::map<std::string, int> out;
    for (const CabinLoad& c : cabins) out[c.cabinClass] = c.passengers;
    return out;
}

const MoneyLine* lineOf(const std::vector<MoneyLine>& lines, const std::string& category) {
    const auto it = std::find_if(lines.begin(), lines.end(), [&](const MoneyLine& l) { return l.category == category; });
    return it == lines.end() ? nullptr : &*it;
}

// Ship 2 (737-800 Premium, at KBFI) and the test journey KBFI–KSAN–KBFI–KSAN–KBFI (leg 2 connecting).
class JourneyPage : public ::testing::Test {
protected:
    void SetUp() override { journey_ = test::createTestJourney(db_); }

    void start() {
        std::string error;
        ASSERT_TRUE(startJourney(db_, journey_, test::k738Ship, &error)) << error;
    }

    // Plans and settles the ship's next leg on day `day`, parking at lat/lon with the given spots.
    SettledFlight flyNext(int day, double lat, double lon, const std::string& from = "", const std::string& to = "") {
        std::string error;
        const FlightAirplane a = *loadFlightAirplane(db_, test::k738Ship);
        const auto leg = nextLegPlan(db_, a, &error);
        EXPECT_TRUE(leg.has_value()) << error;
        if (!leg) return {};
        const FlightDraft d = FlightDraft::forJourneyLeg(a, Rates{}, *leg, checkDestination(db_, a, leg->destinationIcao));
        EXPECT_TRUE(createPlannedFlight(db_, d.toNew("2026-11-23T10:00:00Z", {}), &error).has_value()) << error;
        const auto planned = currentPlannedFlight(db_);
        FlownFlight f;
        f.logFlightId = std::format("2026-12-{:02}T10:30:05.120Z", day);
        f.blockOutAt = std::format("2026-12-{:02}T10:30:05Z", day);
        f.blockInAt = std::format("2026-12-{:02}T13:20:41Z", day);
        f.fuelOutLb = 20000;
        f.fuelInLb = 9400;
        f.inLat = lat;
        f.inLon = lon;
        f.blockS = 10236;
        f.originParking = from;
        f.arrivalParking = to;
        const auto s = settleFlight(db_, *planned, f, Rates{}, &error);
        EXPECT_TRUE(s.has_value()) << error;
        return s.value_or(SettledFlight{});
    }

    JourneyPageFacts facts() {
        const auto f = journeyPageFacts(db_, catalog_, Rates{}, journey_);
        EXPECT_TRUE(f.has_value());
        return f.value_or(JourneyPageFacts{});
    }

    db::Database db_ = test::testAirline();
    Catalog catalog_ = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    std::int64_t journey_ = 0;
};

}  // namespace

TEST_F(JourneyPage, UnknownJourney) {
    EXPECT_FALSE(journeyPageFacts(db_, catalog_, Rates{}, 999).has_value());
}

TEST_F(JourneyPage, FlownLegHasItsFlight) {
    start();
    const SettledFlight one = flyNext(2, kSanLat, kSanLon, "Gate 23", "Gate N12");
    const SettledFlight two = flyNext(3, kBfiLat, kBfiLon);
    const JourneyPageFacts f = facts();
    ASSERT_EQ(f.flown.size(), 4u);
    ASSERT_EQ(f.toFly.size(), 4u);
    ASSERT_TRUE(f.flown[0].has_value());
    ASSERT_TRUE(f.flown[1].has_value());
    EXPECT_EQ(f.flown[0]->flight.logFlightId, one.logFlightId);
    EXPECT_EQ(f.flown[1]->flight.logFlightId, two.logFlightId);
    EXPECT_EQ(f.journey.legs[0].logFlightId, one.logFlightId);
    EXPECT_EQ(f.journey.legs[2].logFlightId, "");
    EXPECT_EQ(f.flown[0]->measured.blockS, 10236);
    EXPECT_EQ(f.flown[0]->flight.originParking, "Gate 23");
    EXPECT_EQ(f.flown[0]->flight.arrivalParking, "Gate N12");
    EXPECT_EQ(f.flown[1]->flight.originParking, "");
    EXPECT_EQ(f.flown[0]->shipLabel, "Ship 2");
    EXPECT_FALSE(f.flown[2].has_value());
    EXPECT_FALSE(f.flown[3].has_value());
    EXPECT_FALSE(f.toFly[0].has_value());
    EXPECT_FALSE(f.toFly[1].has_value());
    EXPECT_TRUE(f.toFly[2].has_value());
    EXPECT_TRUE(f.toFly[3].has_value());
    EXPECT_EQ(f.role, "airliner");
    EXPECT_EQ(f.seatsInstalled, 160);
}

TEST_F(JourneyPage, PreviewAtFullLoad) {
    const JourneyPageFacts f = facts();
    ASSERT_TRUE(f.toFly[0].has_value());
    const LegToFly& leg = *f.toFly[0];
    const FlightAirplane a = *loadFlightAirplane(db_, test::k738Ship);
    const LoadRoll full = fullLoads(a.cabins, a.holds, a.limits, FlightKind::Passenger);
    EXPECT_EQ(byClass(leg.loads.cabins), byClass(full.cabins));
    EXPECT_EQ(leg.loads.cargoLb, full.cargoLb);
    EXPECT_EQ(leg.kind, FlightKind::Passenger);
    EXPECT_DOUBLE_EQ(leg.estimatedBlockHours,
                     estimatedBlockHours(f.journey.legs[0].distanceNm, catalog_.type("737-800")->cruiseSpeedKt));
    ASSERT_TRUE(leg.money.has_value());
    EXPECT_FALSE(leg.money->fuelIncluded);
    EXPECT_NE(lineOf(leg.money->income, "economy_fares"), nullptr);
    EXPECT_EQ(lineOf(leg.money->costs, "fuel"), nullptr);
    const MoneyLine* lease = lineOf(leg.money->costs, "lease");
    ASSERT_NE(lease, nullptr);
    EXPECT_DOUBLE_EQ(lease->rateDollars, static_cast<double>(catalog_.type("737-800")->hourlyLeaseCents) / 100.0);
}

TEST_F(JourneyPage, PreviewUsesTheShipOnIt) {
    ASSERT_TRUE(db_.exec("UPDATE airplane SET hourly_lease_cents = 12500 WHERE airplane_id = 2"));
    start();
    const JourneyPageFacts f = facts();
    ASSERT_TRUE(f.toFly[0].has_value());
    ASSERT_TRUE(f.toFly[0]->money.has_value());
    const MoneyLine* lease = lineOf(f.toFly[0]->money->costs, "lease");
    ASSERT_NE(lease, nullptr);
    EXPECT_DOUBLE_EQ(lease->rateDollars, 125.0);
}

// Review Focus 1: the chain start flew a SimBrief-cut load, so the connecting leg carries the cut one.
TEST_F(JourneyPage, ConnectingPreviewCarriesFlownLoad) {
    start();
    const SettledFlight one = flyNext(2, kSanLat, kSanLon);
    ASSERT_TRUE(db_.exec("UPDATE flight SET cargo_lb = 5000; UPDATE flight_cabin SET passengers = 138 WHERE"
                         " cabin_class = 'economy'"));
    const JourneyPageFacts f = facts();
    ASSERT_TRUE(f.toFly[1].has_value());
    const LegToFly& leg = *f.toFly[1];
    EXPECT_EQ(leg.carriedFromLeg, std::optional<std::size_t>(0));
    EXPECT_TRUE(leg.carriedAsFlown);
    EXPECT_EQ(byClass(leg.loads.cabins), (std::map<std::string, int>{{"economy", 138}, {"first", 12}}));
    EXPECT_EQ(leg.loads.cargoLb, 5000);
}

TEST_F(JourneyPage, ConnectingPreviewBeforeChainStartFlown) {
    const JourneyPageFacts f = facts();
    ASSERT_TRUE(f.toFly[1].has_value());
    const LegToFly& leg = *f.toFly[1];
    const FlightAirplane a = *loadFlightAirplane(db_, test::k738Ship);
    EXPECT_EQ(leg.carriedFromLeg, std::optional<std::size_t>(0));
    EXPECT_FALSE(leg.carriedAsFlown);
    EXPECT_EQ(byClass(leg.loads.cabins), (std::map<std::string, int>{{"economy", 148}, {"first", 12}}));
    EXPECT_EQ(leg.loads.cargoLb, fullLoads(a.cabins, a.holds, a.limits, FlightKind::Passenger).cargoLb);
    EXPECT_FALSE(f.toFly[0]->carriedFromLeg.has_value());
}

TEST_F(JourneyPage, NoProfileNoMoney) {
    NewJourney j;
    j.name = "Economy Loop";
    j.layoutName = "737-800 Economy";
    j.startIcao = "KBFI";
    j.firstFlightNumber = 3000;
    j.legs = {{"KSAN", false}, {"KBFI", false}, {"KSAN", false}, {"KBFI", false}};
    j.createdAt = "2026-12-01T10:00:00Z";
    std::string error;
    const auto id = createJourney(db_, j, &error);
    ASSERT_TRUE(id.has_value()) << error;
    const auto f = journeyPageFacts(db_, catalog_, Rates{}, *id);
    ASSERT_TRUE(f.has_value());
    ASSERT_TRUE(f->toFly[0].has_value());
    EXPECT_FALSE(f->toFly[0]->money.has_value());
}

TEST_F(JourneyPage, LayoutShips) {
    test::addJourneyAirports(db_);
    const std::int64_t far = test::leaseShipAt(db_, "737-800 Premium", "KBOS");
    const std::int64_t busy = test::leaseShipAt(db_, "737-800 Premium", "KSAN");
    const std::int64_t planned = test::leaseShipAt(db_, "737-800 Premium", "KBFI");
    ASSERT_EQ(far, 3);
    NewJourney other;
    other.name = "Other Loop";
    other.layoutName = "737-800 Premium";
    other.startIcao = "KSAN";
    other.firstFlightNumber = 3000;
    other.legs = {{"KBFI", false}, {"KSAN", false}, {"KBFI", false}, {"KSAN", false}};
    other.createdAt = "2026-12-01T10:00:00Z";
    std::string error;
    const auto otherId = createJourney(db_, other, &error);
    ASSERT_TRUE(otherId.has_value()) << error;
    ASSERT_TRUE(startJourney(db_, *otherId, busy, &error)) << error;
    NewPlannedFlight p;
    p.airplaneId = planned;
    p.originIcao = "KBFI";
    p.destinationIcao = "KSAN";
    p.flightNumber = "77";
    p.cabins = {{"economy", 100}};
    p.fuelPriceCentsPer100Lb = 4100;
    p.plannedAt = "2026-12-01T12:00:00Z";
    ASSERT_TRUE(createPlannedFlight(db_, p, &error).has_value()) << error;

    const JourneyPageFacts f = facts();
    ASSERT_EQ(f.canFly.size(), 1u);
    EXPECT_EQ(f.canFly[0].airplaneId, test::k738Ship);
    EXPECT_EQ(f.canFly[0].label, "Ship 2");
    EXPECT_EQ(f.canFly[0].airportIcao, "KBFI");
    ASSERT_EQ(f.layoutShips.size(), 4u);
    EXPECT_EQ(f.layoutShips[0].airplaneId, 2);
    EXPECT_EQ(f.layoutShips[1].airplaneId, far);
    EXPECT_EQ(f.layoutShips[1].airportIcao, "KBOS");
    EXPECT_EQ(f.layoutShips[2].journeyName, "Other Loop");
    EXPECT_TRUE(f.layoutShips[3].plannedFlight);
    EXPECT_FALSE(f.layoutShips[0].plannedFlight);
    EXPECT_FALSE(f.layoutShips[0].awaitingDelivery);
}

// Task 6 (D-314): Live's header names the journey leg, planned or flown.
TEST_F(JourneyPage, PlannedFlightKnowsItsLeg) {
    start();
    std::string error;
    const FlightAirplane a = *loadFlightAirplane(db_, test::k738Ship);
    const auto leg = nextLegPlan(db_, a, &error);
    ASSERT_TRUE(leg.has_value()) << error;
    const FlightDraft d = FlightDraft::forJourneyLeg(a, Rates{}, *leg, checkDestination(db_, a, leg->destinationIcao));
    ASSERT_TRUE(createPlannedFlight(db_, d.toNew("2026-11-23T10:00:00Z", {}), &error).has_value()) << error;
    const auto planned = currentPlannedFlight(db_);
    ASSERT_TRUE(planned.has_value());
    EXPECT_EQ(planned->journeyName, "Around the World");
    EXPECT_EQ(planned->legNumber, 1);
    EXPECT_EQ(planned->legCount, 4);
}

TEST_F(JourneyPage, FlownFlightKnowsItsLeg) {
    start();
    flyNext(2, kSanLat, kSanLon);
    const SettledFlight two = flyNext(3, kBfiLat, kBfiLon);
    const auto flown = flownFlightView(db_, two.logFlightId);
    ASSERT_TRUE(flown.has_value());
    EXPECT_EQ(flown->journeyName, "Around the World");
    EXPECT_EQ(flown->legNumber, 2);
    EXPECT_EQ(flown->legCount, 4);

    // A free flight names none.
    const std::int64_t free = test::insertFlownFlight(db_, test::kBbjShip, "KBFI", "KSAN", "2026-12-09T10:00:00Z");
    ASSERT_GT(free, 0);
    EXPECT_EQ(flownFlightView(db_, "2026-12-09T10:00:00Z")->journeyName, "");
    EXPECT_EQ(flownFlightView(db_, "2026-12-09T10:00:00Z")->legNumber, 0);

    // A deleted journey's flight stays, with no journey.
    ASSERT_TRUE(db_.exec("UPDATE journey SET airplane_id = NULL"));
    std::string error;
    ASSERT_TRUE(deleteJourney(db_, journey_, &error)) << error;
    const auto after = flownFlightView(db_, two.logFlightId);
    ASSERT_TRUE(after.has_value());
    EXPECT_EQ(after->journeyName, "");
}
