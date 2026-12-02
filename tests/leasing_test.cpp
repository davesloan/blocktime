// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <chrono>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "airline_db.h"
#include "airline_queries.h"
#include "catalog.h"
#include "fleet_rules.h"
#include "leasing.h"
#include "rates.h"

using namespace blocktime;
using namespace std::chrono;

namespace {

constexpr Date d(int y, unsigned m, unsigned day) { return Date{year{y}, month{m}, std::chrono::day{day}}; }

// N814SX's SimBrief airframe (docs/notes/simbrief-airframes.md), with another registration and Internal ID.
SimbriefReading bbjReading(const std::string& registration, const std::string& internalId) {
    SimbriefReading r;
    r.registration = registration;
    r.finNumber = "1001";
    r.internalId = internalId;
    r.baseType = "BBJ2";
    r.weightUnits = "LBS";
    r.maxPassengers = 48;
    r.passengerWeightLb = 190;
    r.bagWeightLb = 55;
    r.emptyWeightLb = 102187;
    r.mzfwLb = 138300;
    r.mtowLb = 174700;
    r.mlwLb = 146300;
    r.maxFuelLb = 69986;
    r.maxCargoLb = 17645;
    r.minRunwayFt = 7000;
    return r;
}

SimbriefReading b738Reading(const std::string& registration, const std::string& internalId) {
    SimbriefReading r = bbjReading(registration, internalId);
    r.finNumber = "";
    r.baseType = "B738";
    r.maxPassengers = 160;
    r.emptyWeightLb = 91300;
    r.maxCargoLb = 18000;
    return r;
}

class Leasing : public ::testing::Test {
protected:
    void SetUp() override {
        std::string error;
        ASSERT_TRUE(migrateAirlineDatabase(db_, &error)) << error;
        ASSERT_TRUE(db_.exec(
            "INSERT INTO airport (icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
            " longest_runway_ft) VALUES"
            " ('KBFI', 'Boeing Field', 47.53, -122.30, 21, 'US', 'America/Los_Angeles', 10007),"
            " ('KSAN', 'San Diego', 32.73, -117.19, 17, 'US', 'America/Los_Angeles', 9401),"
            " ('KSHT', 'Short Field', 47.0, -120.0, 1000, 'US', 'America/Los_Angeles', 5000)"));
        catalog_ = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
        ASSERT_EQ(catalog_.types.size(), 7u);
        config_.identity = {"BlockTime Air", "BTA", "BLOCKTIME"};
        config_.foundedOn = d(2026, 11, 22);
        ASSERT_TRUE(syncCatalogTypes(db_, catalog_, &error)) << error;
    }

    LeaseRequest bbj(const std::string& registration, const std::string& internalId, Date today) const {
        return {bbjReading(registration, internalId), catalog_.type("737-800 BBJ2"),
                catalog_.airframe("737-800 BBJ2 VIP"), "", std::nullopt, today};
    }
    LeaseRequest b738(const std::string& registration, const std::string& internalId, Date today) const {
        return {b738Reading(registration, internalId), catalog_.type("737-800"), catalog_.airframe("737-800 Two-class"),
                "", std::nullopt, today};
    }

    std::int64_t lease(const LeaseRequest& request) {
        const LeaseResult result = leaseAirplane(db_, request, rates_, slots_);
        EXPECT_EQ(result.refusal, "");
        EXPECT_TRUE(result.airplaneId.has_value());
        return result.airplaneId.value_or(0);
    }

    std::int64_t count(const std::string& sql) {
        db::Statement q(db_, sql);
        EXPECT_TRUE(q.next()) << q.error();
        return q.integer(0);
    }

    db::Database db_ = db::Database::openInMemory();
    Catalog catalog_;
    AirlineConfig config_;
    Rates rates_;
    std::optional<int> slots_ = 10;  // the lease tests aren't about slots; the slot tests clear it
};

}  // namespace

TEST_F(Leasing, LeaseFromReadingWritesEverything) {
    const auto id = lease(b738("N738SX", "1_1", d(2026, 11, 22)));
    const std::vector<AirplaneView> airplanes = listAirplanes(db_);
    ASSERT_EQ(airplanes.size(), 1u);
    const AirplaneView& a = airplanes[0];
    EXPECT_EQ(a.registration, "N738SX");
    EXPECT_EQ(a.tailNumber, "");
    EXPECT_EQ(a.typeCode, "737-800");
    EXPECT_EQ(a.airframeName, "737-800 Two-class");
    EXPECT_EQ(a.locationIcao, "KBFI");
    EXPECT_EQ(a.fuelOnBoardLb, 0);
    EXPECT_TRUE(a.awaitingDelivery);
    EXPECT_EQ(count("SELECT simbrief_airframe_id = '1_1' FROM airplane"), 1);
    EXPECT_EQ(count("SELECT seats FROM airplane_cabin WHERE cabin_class = 'first'"), 12);
    EXPECT_EQ(count("SELECT seats FROM airplane_cabin WHERE cabin_class = 'economy'"), 148);
    EXPECT_EQ(count("SELECT max_lb FROM airplane_hold WHERE hold = 'forward'"), 8003);
    EXPECT_EQ(count("SELECT max_lb FROM airplane_hold WHERE hold = 'aft'"), 9997);
    EXPECT_EQ(count("SELECT ratio FROM airplane_hold WHERE hold = 'aft'"), 5);
    const auto limits = airplaneLimits(db_, id);
    ASSERT_TRUE(limits.has_value());
    EXPECT_EQ(limits->minRunwayFt, 7000);
    EXPECT_EQ(limits->mlwLb, 146300);
    EXPECT_EQ(limits->passengerWeightLb, 190);
    EXPECT_EQ(limits->bagWeightLb, 55);
    EXPECT_EQ(limits->maxPayloadLb, 47000);  // MZFW 138,300 - empty 91,300
    EXPECT_EQ(count("SELECT mtow_lb FROM airplane_simbrief"), 174700);
    EXPECT_EQ(count("SELECT max_cargo_lb FROM airplane_simbrief"), 18000);
    EXPECT_EQ(count("SELECT max_passengers FROM airplane_simbrief"), 160);
    EXPECT_EQ(count("SELECT hourly_lease_cents FROM airplane"), 94'000);
    EXPECT_TRUE(listLedger(db_).empty());
}

// D-284: the lease is a line on each flight, so leasing copies the type's hourly rate and posts nothing.
TEST_F(Leasing, LeaseWritesHourlyRateAndPostsNothing) {
    lease(b738("N738SX", "1_1", d(2026, 11, 22)));
    EXPECT_EQ(count("SELECT hourly_lease_cents FROM airplane"), 94'000);
    EXPECT_EQ(count("SELECT count(*) FROM ledger_line"), 0);
}

// D-287: instant delivery is free. The airplane is there at once with nothing on board.
TEST_F(Leasing, InstantDeliveryIsFree) {
    LeaseRequest r = b738("N738SX", "1_1", d(2026, 11, 22));
    r.instantDeliveryIcao = "KSAN";
    lease(r);
    const AirplaneView a = listAirplanes(db_)[0];
    EXPECT_EQ(a.locationIcao, "KSAN");
    EXPECT_FALSE(a.awaitingDelivery);
    EXPECT_EQ(a.fuelOnBoardLb, 0);
    EXPECT_EQ(count("SELECT COUNT(*) FROM instant_delivery"), 1);
    EXPECT_EQ(count("SELECT count(*) FROM ledger_line"), 0);
}

TEST_F(Leasing, FinNumberIsTheTailAndFlightNumberIsKept) {
    LeaseRequest r = bbj("N814SX", "1_1", d(2026, 11, 22));
    r.flightNumber = "8";
    lease(r);
    EXPECT_EQ(listAirplanes(db_)[0].tailNumber, "1001");
    EXPECT_EQ(count("SELECT CAST(free_flight_number AS INTEGER) FROM airplane"), 8);
    EXPECT_EQ(count("SELECT max_lb FROM airplane_hold WHERE hold = 'forward'"), 7842);
    EXPECT_EQ(count("SELECT max_lb FROM airplane_hold WHERE hold = 'aft'"), 9803);
}

// Review Focus 4: delivering to the factory itself costs nothing and the plane is delivered there.
TEST_F(Leasing, InstantDeliveryToFactoryIsFree) {
    LeaseRequest r = b738("N738SX", "1_1", d(2026, 11, 22));
    r.instantDeliveryIcao = "KBFI";
    lease(r);
    const AirplaneView a = listAirplanes(db_)[0];
    EXPECT_EQ(a.locationIcao, "KBFI");
    EXPECT_FALSE(a.awaitingDelivery);
    EXPECT_EQ(count("SELECT COUNT(*) FROM instant_delivery"), 0);
    EXPECT_EQ(cashCents(db_), 0);
}

TEST_F(Leasing, RefusalsWriteNothing) {
    lease(b738("N738SX", "1_1", d(2026, 11, 22)));
    const auto airplanes = count("SELECT COUNT(*) FROM airplane");
    const auto lines = count("SELECT COUNT(*) FROM ledger_line");
    const auto refused = [&](const LeaseRequest& r, std::optional<int> slots, const std::string& expected) {
        EXPECT_EQ(leaseRefusal(db_, r, rates_, slots), expected);
        const LeaseResult result = leaseAirplane(db_, r, rates_, slots);
        EXPECT_FALSE(result.airplaneId.has_value()) << expected;
        EXPECT_EQ(result.refusal, expected);
        EXPECT_EQ(count("SELECT COUNT(*) FROM airplane"), airplanes);
        EXPECT_EQ(count("SELECT COUNT(*) FROM ledger_line"), lines);
    };
    refused(b738("N738TT", "1_2", d(2026, 11, 22)), 1,
            "All 1 slots are in use. Slot 2 comes at 0 hours flown (you have 0.0).");
    LeaseRequest seats = b738("N738TT", "1_2", d(2026, 11, 22));
    seats.reading.maxPassengers = 184;
    refused(seats, 10, "SimBrief's Max Passengers is 184, but 737-800 Two-class has 160 seats.");
    refused(b738("N738SX", "1_2", d(2026, 11, 22)), 10, "N738SX is already in the fleet.");
    refused(b738("N738TT", "1_1", d(2026, 11, 22)), 10, "SimBrief airframe 1_1 already belongs to N738SX.");
    LeaseRequest missing = b738("N738TT", "1_2", d(2026, 11, 22));
    missing.reading.mlwLb.reset();
    refused(missing, 10, "Not read yet: Max Landing Weight.");
    LeaseRequest base = b738("N738TT", "1_2", d(2026, 11, 22));
    base.reading.baseType = "B77W";
    refused(base, 10, "SimBrief's base type B77W isn't a 737-800.");
    LeaseRequest unknown = b738("N738TT", "1_2", d(2026, 11, 22));
    unknown.instantDeliveryIcao = "KXXX";
    refused(unknown, 10, "KXXX isn't in the airport data.");
    LeaseRequest shortField = b738("N738TT", "1_2", d(2026, 11, 22));
    shortField.instantDeliveryIcao = "KSHT";
    refused(shortField, 10, "KSHT's longest runway is 5,000 ft; N738TT needs 7,000 ft.");
    EXPECT_EQ(leaseRefusal(db_, b738("N738TT", "1_2", d(2026, 11, 22)), rates_, 10), "");  // and a good one passes
}

// Review Focus 5 (milestone 18): a brand-new airline at $0 can lease its first airplanes.
TEST_F(Leasing, NewAirlineAtZeroCanLease) {
    EXPECT_EQ(cashCents(db_), 0);
    EXPECT_EQ(leaseRefusal(db_, b738("N738SX", "1_1", d(2026, 11, 22)), rates_, slots_), "");
}

// Below $0 a lease is refused, checked again inside the lease's own transaction (design.md §5).
TEST_F(Leasing, BelowZeroRefuses) {
    ASSERT_TRUE(db_.exec("INSERT INTO ledger_line (category, posted_at, amount_cents)"
                         " VALUES ('fuel', '2026-11-21T00:00:00Z', -500)"));
    const std::string why = "Cash is below zero (−$5). Fly a leg to bring it back first.";
    EXPECT_EQ(leaseRefusal(db_, b738("N738SX", "1_1", d(2026, 11, 22)), rates_, slots_), why);
    const LeaseResult result = leaseAirplane(db_, b738("N738SX", "1_1", d(2026, 11, 22)), rates_, slots_);
    EXPECT_FALSE(result.airplaneId.has_value());
    EXPECT_EQ(result.refusal, why);
    EXPECT_EQ(count("SELECT COUNT(*) FROM airplane"), 0);
}

TEST_F(Leasing, DuplicateFlightNumberIsRefused) {
    LeaseRequest first = bbj("N814SX", "1_1", d(2026, 11, 22));
    first.flightNumber = "8";
    lease(first);
    LeaseRequest second = b738("N738SX", "1_2", d(2026, 11, 22));
    second.flightNumber = "8";
    EXPECT_EQ(leaseAirplane(db_, second, rates_, slots_).refusal, "Flight number 8 belongs to N814SX.");
}

TEST_F(Leasing, ReturnedRegistrationCanBeLeasedAgain) {
    lease(b738("N738SX", "1_1", d(2026, 11, 22)));
    ASSERT_TRUE(db_.exec("UPDATE airplane SET returned_on = '2026-11-25', return_reason = 'returned'"));
    lease(b738("N738SX", "1_1", d(2026, 11, 26)));
    EXPECT_EQ(count("SELECT COUNT(*) FROM airplane WHERE registration = 'N738SX'"), 2);
}

TEST_F(Leasing, TransactionThatCantStartWritesNothing) {
    ASSERT_TRUE(db_.exec("BEGIN"));  // an open transaction makes the lease's own BEGIN fail
    const LeaseResult result = leaseAirplane(db_, bbj("N738BT", "1_1", d(2026, 11, 22)), rates_, slots_);
    ASSERT_TRUE(db_.exec("COMMIT"));
    EXPECT_NE(result.refusal, "");
    EXPECT_EQ(count("SELECT COUNT(*) FROM airplane"), 0);
}

TEST_F(Leasing, TypesRefreshFromCatalog) {
    lease(bbj("N738BT", "1_1", d(2026, 11, 22)));
    for (CatalogType& t : catalog_.types) {
        if (t.code == "737-800 BBJ2") {
            t.turnaroundMin = 40;
            t.hourlyLeaseCents = 70'000;
        }
    }
    std::string error;
    ASSERT_TRUE(syncCatalogTypes(db_, catalog_, &error)) << error;
    EXPECT_EQ(count("SELECT turnaround_min FROM aircraft_type WHERE code = '737-800 BBJ2'"), 40);
    EXPECT_EQ(count("SELECT COUNT(*) FROM aircraft_type"), 7);
    EXPECT_EQ(count("SELECT hourly_lease_cents FROM airplane"), 60'000);  // the leased rate stays (D-082, D-284)
}

TEST_F(Leasing, TypeSyncWritesSimFolders) {
    db::Statement q(db_, "SELECT sim_folder FROM aircraft_type WHERE code = '737-800 BBJ2'");
    ASSERT_TRUE(q.next());
    EXPECT_EQ(q.text(0), "PMDG 737-800BBJ2");
}

TEST_F(Leasing, SlotsEarnedFromHoursAndReturnedPlanesDontCount) {
    slots_.reset();  // earned from hours, as in the app
    lease(bbj("N738AA", "1_1", d(2026, 11, 22)));
    lease(bbj("N738BB", "1_2", d(2026, 11, 22)));
    EXPECT_EQ(leaseAirplane(db_, bbj("N738CC", "1_3", d(2026, 11, 22)), rates_, slots_).refusal,
              "All 2 slots are in use. Slot 3 comes at 10 hours flown (you have 0.0).");

    // Ten hours of flights earn slot 3.
    ASSERT_TRUE(db_.exec(
        "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
        " planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at,"
        " block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb)"
        " SELECT 'a', airplane_id, '1', 'vip', 1, 2, 2, 0, 4100, '2026-11-23T00:00:00Z',"
        " '2026-11-23T01:00:00Z', '2026-11-23T11:00:00Z', 0, 20000, 5000 FROM airplane WHERE registration = 'N738AA'"));
    lease(bbj("N738CC", "1_3", d(2026, 11, 23)));

    ASSERT_TRUE(db_.exec("UPDATE airplane SET returned_on = '2026-11-23', return_reason = 'returned'"
                         " WHERE registration = 'N738BB'"));
    lease(bbj("N738DD", "1_4", d(2026, 11, 23)));
    EXPECT_EQ(count("SELECT COUNT(*) FROM airplane WHERE returned_on IS NULL"), 3);
}

TEST_F(Leasing, AirplaneViewCountsFlightsAndHours) {
    lease(bbj("N738BT", "1_1", d(2026, 11, 22)));
    ASSERT_TRUE(db_.exec(
        "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
        " planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at,"
        " block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb)"
        " SELECT 'a', airplane_id, '1', 'vip', 1, 2, 2, 0, 4100, '2026-11-23T00:00:00Z',"
        " '2026-11-23T01:00:00Z', '2026-11-23T03:30:00Z', 0, 20000, 5000 FROM airplane"));
    const auto planes = listAirplanes(db_);
    ASSERT_EQ(planes.size(), 1u);
    EXPECT_EQ(planes[0].flights, 1);
    EXPECT_DOUBLE_EQ(planes[0].blockHours, 2.5);
}

namespace {

std::vector<std::string> changeLines(const RereadPlan& plan) {
    std::vector<std::string> out;
    for (const RereadChange& c : plan.changes) out.push_back(c.label + ": " + c.before + " → " + c.after);
    return out;
}

}  // namespace

// D-284: returning frees the slot and refunds nothing, since nothing was charged ahead.
TEST_F(Leasing, ReturnPostsNothing) {
    const auto id = lease(bbj("N814SX", "1_1", d(2026, 11, 22)));
    EXPECT_EQ(returnAirplane(db_, id, d(2026, 11, 27)), "");
    EXPECT_EQ(count("SELECT returned_on = '2026-11-27' AND return_reason = 'returned' FROM airplane"), 1);
    EXPECT_EQ(count("SELECT count(*) FROM ledger_line"), 0);
    EXPECT_EQ(count("SELECT COUNT(*) FROM airplane WHERE returned_on IS NULL"), 0);
    EXPECT_NE(returnAirplane(db_, id, d(2026, 11, 28)), "");  // already returned
}

TEST_F(Leasing, ReturnRefusedWithPlannedFlight) {
    const auto id = lease(bbj("N814SX", "1_1", d(2026, 11, 22)));
    ASSERT_TRUE(db_.exec("INSERT INTO planned_flight (airplane_id, origin_airport_id, destination_airport_id,"
                         " flight_number, kind, cargo_lb, fuel_price_cents_per_100lb, planned_at)"
                         " VALUES (" + std::to_string(id) + ", 1, 2, '8', 'vip', 0, 4100, '2026-11-23T14:00:00Z')"));
    EXPECT_EQ(returnAirplane(db_, id, d(2026, 11, 27)), "N814SX has a flight planned. Settle or cancel it first.");
    EXPECT_EQ(count("SELECT COUNT(*) FROM airplane WHERE returned_on IS NULL"), 1);
}

TEST_F(Leasing, RereadShowsOnlyChanges) {
    const auto id = lease(b738("N738SX", "1_1", d(2026, 11, 22)));
    SimbriefReading r = b738Reading("N738SX", "1_1");
    r.bagWeightLb = 80;
    r.maxCargoLb = 20000;
    const RereadPlan plan = planReread(db_, catalog_, id, r, catalog_.airframe("737-800 Two-class"));
    EXPECT_EQ(plan.refusal, "");
    EXPECT_EQ(changeLines(plan), (std::vector<std::string>{"Bag weight: 55 lb → 80 lb",
                                                           "Max cargo: 18,000 lb → 20,000 lb",
                                                           "Forward hold: 8,003 lb → 8,893 lb",
                                                           "Aft hold: 9,997 lb → 11,107 lb"}));
    EXPECT_EQ(applyReread(db_, catalog_, id, r, catalog_.airframe("737-800 Two-class"), "2026-11-27T10:00:00Z"), "");
    EXPECT_EQ(airplaneLimits(db_, id)->bagWeightLb, 80);
    EXPECT_EQ(count("SELECT max_lb FROM airplane_hold WHERE hold = 'aft'"), 11107);
    EXPECT_EQ(count("SELECT max_cargo_lb FROM airplane_simbrief"), 20000);
    EXPECT_TRUE(planReread(db_, catalog_, id, r, catalog_.airframe("737-800 Two-class")).changes.empty());
}

TEST_F(Leasing, RereadRefusesOtherTypeAndRegistration) {
    const auto id = lease(b738("N738SX", "1_1", d(2026, 11, 22)));
    SimbriefReading other = b738Reading("N738SX", "1_1");
    other.baseType = "B77W";
    EXPECT_EQ(planReread(db_, catalog_, id, other, catalog_.airframe("737-800 Two-class")).refusal,
              "SimBrief's base type B77W isn't a 737-800.");
    const SimbriefReading renamed = b738Reading("N999XX", "1_1");
    EXPECT_EQ(planReread(db_, catalog_, id, renamed, catalog_.airframe("737-800 Two-class")).refusal,
              "This screenshot is for N999XX, not N738SX. A new registration is a new lease.");
    EXPECT_NE(applyReread(db_, catalog_, id, renamed, catalog_.airframe("737-800 Two-class"), "2026-11-27T10:00:00Z"), "");
    EXPECT_EQ(count("SELECT COUNT(*) FROM airplane WHERE registration = 'N999XX'"), 0);
}

TEST_F(Leasing, RereadLayoutChangeReplacesCabins) {
    const auto id = lease(b738("N738SX", "1_1", d(2026, 11, 22)));
    SimbriefReading r = b738Reading("N738SX", "1_1");
    r.maxPassengers = 184;
    EXPECT_EQ(planReread(db_, catalog_, id, r, catalog_.airframe("737-800 Two-class")).refusal,
              "SimBrief's Max Passengers is 184, but 737-800 Two-class has 160 seats.");
    const RereadPlan plan = planReread(db_, catalog_, id, r, catalog_.airframe("737-800 All-economy"));
    EXPECT_EQ(plan.refusal, "");
    EXPECT_EQ(changeLines(plan), (std::vector<std::string>{"Max passengers: 160 → 184",
                                                           "Layout: 737-800 Two-class → 737-800 All-economy",
                                                           "Forward hold: 8,003 lb → 7,941 lb",
                                                           "Aft hold: 9,997 lb → 10,059 lb"}));
    EXPECT_EQ(applyReread(db_, catalog_, id, r, catalog_.airframe("737-800 All-economy"), "2026-11-27T10:00:00Z"), "");
    EXPECT_EQ(count("SELECT COUNT(*) FROM airplane_cabin"), 1);
    EXPECT_EQ(count("SELECT seats FROM airplane_cabin WHERE cabin_class = 'economy'"), 184);
    EXPECT_EQ(listAirplanes(db_)[0].airframeName, "737-800 All-economy");
}

TEST_F(Leasing, FirstReadOfAnOldAirplaneInsertsItsSimbriefRow) {
    const auto id = lease(b738("N738SX", "1_1", d(2026, 11, 22)));
    ASSERT_TRUE(db_.exec("DELETE FROM airplane_simbrief"));  // as if leased before milestone 15b
    const SimbriefReading r = b738Reading("N738SX", "1_1");
    const RereadPlan plan = planReread(db_, catalog_, id, r, catalog_.airframe("737-800 Two-class"));
    EXPECT_EQ(plan.refusal, "");
    EXPECT_EQ(changeLines(plan).front(), "Empty weight: — → 91,300 lb");
    EXPECT_EQ(applyReread(db_, catalog_, id, r, catalog_.airframe("737-800 Two-class"), "2026-11-27T10:00:00Z"), "");
    EXPECT_EQ(count("SELECT COUNT(*) FROM airplane_simbrief"), 1);
}

TEST_F(Leasing, RereadRefusesAnInternalIdAnotherPlaneUses) {
    lease(bbj("N814SX", "1_9", d(2026, 11, 22)));
    const auto id = lease(b738("N738SX", "1_1", d(2026, 11, 22)));
    EXPECT_EQ(planReread(db_, catalog_, id, b738Reading("N738SX", "1_9"), catalog_.airframe("737-800 Two-class")).refusal,
              "SimBrief airframe 1_9 already belongs to N814SX.");
}

// Final review: a 0 that the schema would reject is refused in words, not with a CHECK error.
TEST_F(Leasing, ZeroValuesAreRefused) {
    LeaseRequest r = b738("N738SX", "1_1", d(2026, 11, 22));
    r.reading.mtowLb = 0;
    r.reading.minRunwayFt = 0;
    EXPECT_EQ(leaseRefusal(db_, r, rates_, slots_), "Must be more than 0: Max Takeoff Weight, Min Runway.");
    EXPECT_EQ(leaseAirplane(db_, r, rates_, slots_).refusal, "Must be more than 0: Max Takeoff Weight, Min Runway.");
    EXPECT_EQ(count("SELECT COUNT(*) FROM airplane"), 0);
    const auto id = lease(b738("N738SX", "1_1", d(2026, 11, 22)));
    SimbriefReading zero = b738Reading("N738SX", "1_1");
    zero.maxCargoLb = 0;
    EXPECT_EQ(planReread(db_, catalog_, id, zero, catalog_.airframe("737-800 Two-class")).refusal,
              "Must be more than 0: Max Cargo Weight.");
}

// Final review: a re-read whose seat count no layout of the type has says so, rather than "pick a layout".
TEST_F(Leasing, RereadSaysWhenNoLayoutHasTheSeats) {
    const auto id = lease(bbj("N814SX", "1_1", d(2026, 11, 22)));
    SimbriefReading r = bbjReading("N814SX", "1_1");
    r.maxPassengers = 50;
    EXPECT_EQ(planReread(db_, catalog_, id, r, nullptr).refusal, "No 737-800 BBJ2 layout has SimBrief's 50 seats.");
}
