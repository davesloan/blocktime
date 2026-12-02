// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Migration 16's reset (docs/money.md "The reset", D-288): every settled flight priced again with the frozen rates,
// accepted breakdowns replaced, the ledger nothing but flight lines.

#include <cstdlib>
#include <filesystem>
#include <format>
#include <iostream>
#include <map>
#include <numbers>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "accepted_breakdown.h"
#include "airline_db.h"
#include "airline_queries.h"
#include "catalog.h"
#include "leasing.h"
#include "money_reset.h"
#include "pricing.h"
#include "rates.h"
#include "settled_money.h"
#include "sqlite_db.h"

using namespace blocktime;
namespace fs = std::filesystem;

namespace {

// 500 nm east of (0, 0) along the equator.
const double kDestinationLon = 500.0 * 1852.0 / 6371000.0 * 180.0 / std::numbers::pi;

// An airline at schema 14 with the old money: an opening cash line, a lease month, a refund and an instant delivery's
// fee, and five flights (docs/money.md's reset tests).
db::Database schema14Airline() {
    db::Database d = db::Database::openInMemory();
    std::string error;
    EXPECT_TRUE(migrateAirlineDatabaseTo(d, 14, &error)) << error;
    EXPECT_TRUE(d.exec(std::format(
        "INSERT INTO airport (airport_id, icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
        "  longest_runway_ft) VALUES (1, 'AAAA', 'Origin', 0, 0, 0, 'US', 'UTC', 10000),"
        "  (2, 'BBBB', 'Destination', 0, {:.12f}, 0, 'US', 'UTC', 10000);"
        "INSERT INTO aircraft_type (aircraft_type_id, code, family, role, turnaround_min, cruise_speed_kt) VALUES"
        "  (1, '737-800', '737', 'airliner', 35, 450), (2, '737-800 BBJ2', '737', 'executive', 35, 450),"
        "  (3, '777-300ER', '777', 'airliner', 60, 490);"
        "INSERT INTO airplane (airplane_id, registration, aircraft_type_id, airframe_name, simbrief_airframe_id,"
        "  leased_on, monthly_lease_cents, location_airport_id, fuel_on_board_lb, awaiting_delivery, returned_on,"
        "  return_reason) VALUES"
        "  (1, 'N1', 1, '737-800 Two-class', 's1', '2026-11-22', 23500000, 2, 0, 0, NULL, NULL),"
        "  (2, 'N2', 2, '737-800 BBJ2 VIP', 's2', '2026-11-22', 15000000, 2, 0, 0, NULL, NULL),"
        "  (3, 'N3', 3, '777-300ER Standard', 's3', '2026-11-22', 38500000, 2, 0, 0, '2026-11-28', 'returned');"
        "INSERT INTO airplane_cabin (airplane_id, cabin_class, seats) VALUES (1, 'business', 12), (1, 'economy', 150),"
        "  (2, 'economy', 48), (3, 'first', 12), (3, 'business', 42), (3, 'economy', 316);"
        "INSERT INTO airplane_limits (airplane_id, min_runway_ft, mlw_lb, passenger_weight_lb, bag_weight_lb,"
        "  max_payload_lb) VALUES (1, 7000, 146300, 190, 55, 47000), (2, 7000, 144000, 190, 55, 36000),"
        "  (3, 9000, 554000, 190, 55, 150000);"
        "INSERT INTO ledger_line (ledger_line_id, category, posted_at, amount_cents) VALUES"
        "  (1, 'opening_cash', '2026-11-22T00:00:00Z', 500000000), (2, 'lease', '2026-11-22T00:00:00Z', -23500000),"
        "  (3, 'lease_refund', '2026-11-28T00:00:00Z', 1000000), (4, 'delivery_fee', '2026-11-22T00:00:00Z', -500000),"
        "  (5, 'economy_fares', '2026-11-24T12:00:00Z', 1912500);"
        "INSERT INTO lease_charge (ledger_line_id, airplane_id, period_start) VALUES (2, 1, '2026-11-22');"
        "INSERT INTO lease_refund (ledger_line_id, airplane_id) VALUES (3, 3);"
        "INSERT INTO instant_delivery (instant_delivery_id, airplane_id, from_airport_id, to_airport_id)"
        "  VALUES (1, 2, 1, 2);"
        "INSERT INTO instant_delivery_line (ledger_line_id, instant_delivery_id) VALUES (4, 1);"
        "INSERT INTO flight (flight_id, log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
        "  planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at,"
        "  block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb) VALUES"
        "  (1, 'F1', 1, '1', 'delivery', 1, 2, 2, 0, 4100, '2026-11-23T09:00:00Z', '2026-11-23T10:00:00Z',"
        "   '2026-11-23T11:30:00Z', 0, 10000, 4000),"
        "  (2, 'F2', 1, '2', 'passenger', 1, 2, 2, 3000, 4100, '2026-11-24T09:00:00Z', '2026-11-24T10:00:00Z',"
        "   '2026-11-24T12:00:00Z', 2000, 15400, 5000),"
        "  (3, 'F3', 2, '3', 'vip', 1, 2, 2, 0, 4100, '2026-11-25T09:00:00Z', '2026-11-25T10:00:00Z',"
        "   '2026-11-25T11:30:00Z', 0, 8000, 3000),"
        "  (4, 'F4', 2, '4', 'charter', 1, 2, 2, 0, 4100, '2026-11-26T09:00:00Z', '2026-11-26T10:00:00Z',"
        "   '2026-11-26T11:15:00Z', 1000, 6000, 2000),"
        "  (5, 'F5', 3, '5', 'passenger', 1, 2, 2, 0, 4100, '2026-11-27T09:00:00Z', '2026-11-27T10:00:00Z',"
        "   '2026-11-27T11:40:00Z', 5000, 30000, 12000);"
        "INSERT INTO flight_cabin (flight_id, cabin_class, passengers) VALUES (2, 'economy', 150), (2, 'business', 12),"
        "  (3, 'economy', 20), (4, 'economy', 20), (5, 'first', 10), (5, 'business', 40), (5, 'economy', 300);"
        "INSERT INTO flight_plan (flight_id, request_id, generated_at, imported_at, route, origin_runway,"
        "  destination_runway, cruise_altitude_ft, est_block_s, ramp_fuel_lb, enroute_burn_lb, est_landing_weight_lb,"
        "  origin_transition_altitude_ft, destination_transition_level_ft, ofp_json) VALUES (2, 'r2',"
        "  '2026-11-24T09:05:00Z', '2026-11-24T09:06:00Z', 'DCT', '09', '27', 35000, 6840, 15000, 10000, 140000,"
        "  18000, 18000, '{{}}');"
        "INSERT INTO flight_money_line (ledger_line_id, flight_id) VALUES (5, 2);"
        "INSERT INTO accepted_breakdown (accepted_breakdown_id, accepted_at, at_block_out) VALUES"
        "  (1, '2026-11-24T09:30:00Z', 0);"
        "INSERT INTO accepted_line (accepted_breakdown_id, position, category, label, cents, rate_micro_dollars,"
        "  rate_basis, rate_unit) VALUES (1, 0, 'economy_fares', 'Economy fares', 1912500, 127500000, 1, ''),"
        "  (1, 1, 'fuel', 'Fuel', -533500, 41000000, 100, 'lb');"
        "INSERT INTO accepted_line_quantity (accepted_breakdown_id, position, quantity_position, value, unit) VALUES"
        "  (1, 0, 0, 150, 'passengers'), (1, 1, 0, 13000, 'lb');"
        "INSERT INTO flight_acceptance (flight_id, accepted_breakdown_id) VALUES (2, 1);",
        kDestinationLon),
        &error))
        << error;
    return d;
}

db::Database resetAirline() {
    db::Database d = schema14Airline();
    std::string error;
    EXPECT_TRUE(migrateAirlineDatabase(d, &error)) << error;
    return d;
}

// The flight's ledger lines by category.
std::map<std::string, Cents> linesOf(db::Database& d, std::int64_t flightId) {
    std::map<std::string, Cents> out;
    db::Statement q(d, "SELECT l.category, l.amount_cents FROM ledger_line l JOIN flight_money_line f"
                       " USING (ledger_line_id) WHERE f.flight_id = ?");
    q.bind(1, flightId);
    while (q.next()) out[q.text(0)] += q.integer(1);
    return out;
}

Cents sum(const std::map<std::string, Cents>& lines) {
    Cents total = 0;
    for (const auto& [category, cents] : lines) total += cents;
    return total;
}

std::int64_t integer(db::Database& d, const std::string& sql) {
    db::Statement q(d, sql);
    EXPECT_TRUE(q.next()) << q.error();
    return q.integer(0);
}

FlightView viewOf(db::Database& d, const std::string& logFlightId) {
    for (const FlightView& f : listFlights(d)) {
        if (f.logFlightId == logFlightId) return f;
    }
    ADD_FAILURE() << logFlightId << " not listed";
    return {};
}

// The inputs every unaccepted flight shares: 500 nm, no plan.
PriceInput base(FlightKind kind, std::string family, std::string role, int seats, int cruiseKt, int mlwLb,
                Cents leasePerHour) {
    PriceInput in;
    in.kind = kind;
    in.family = std::move(family);
    in.role = std::move(role);
    in.seatsInstalled = seats;
    in.distanceNm = 500;
    in.cruiseSpeedKt = cruiseKt;
    in.mlwLb = mlwLb;
    in.fuelPriceCentsPer100Lb = 4100;
    in.leaseCentsPerHour = leasePerHour;
    return in;
}

}  // namespace

// Release-time checks (review, milestone 18): the migration's frozen copies equal what shipped with it.
constexpr const char* kReleaseCheck =
    "This is a release-time check for 0.22.0. If it fails after a later change to the rates or the aircraft files, "
    "delete this test: never edit resetRates() or kMigration16, which must keep giving the same answer.";

TEST(MoneyReset, FrozenRatesEqualTodaysDefaults) { EXPECT_EQ(resetRates(), Rates{}) << kReleaseCheck; }

TEST(MoneyReset, DeliveryIsBonusOnly) {
    db::Database d = resetAirline();
    EXPECT_EQ(linesOf(d, 1), (std::map<std::string, Cents>{{"self_delivery_bonus", 100000}}));
}

TEST(MoneyReset, CharterHandWorked) {
    db::Database d = resetAirline();
    // 1:15 block, no plan (the estimate is 1.61 h, under the 2 h minimum), 20 passengers, 5,000 lb added.
    const std::map<std::string, Cents> expected{
        {"charter", 2500000},     {"landing_fee", -65000},        {"ga_services", -150000}, {"atc", -50000},
        {"catering", -20000},     {"pilots", -62500},             {"flight_attendants", -28000},
        {"maintenance", -37500},  {"lease", -75000},              {"fuel", -205000}};
    EXPECT_EQ(linesOf(d, 4), expected);
    EXPECT_EQ(sum(linesOf(d, 4)), 1807000);
}

TEST(MoneyReset, AcceptedBreakdownRepriced) {
    db::Database d = resetAirline();
    const auto accepted = flightAcceptance(d, 2);
    ASSERT_TRUE(accepted.has_value());
    EXPECT_EQ(accepted->acceptedAt, "2026-11-24T09:30:00Z");  // kept
    const MoneyLine* economy = nullptr;
    const MoneyLine* lease = nullptr;
    for (const auto* lines : {&accepted->money.income, &accepted->money.costs}) {
        for (const MoneyLine& m : *lines) {
            if (m.category == "economy_fares") economy = &m;
            if (m.category == "lease") lease = &m;
        }
    }
    ASSERT_NE(economy, nullptr);
    ASSERT_NE(lease, nullptr);
    EXPECT_EQ(economy->rateDollars, 140);
    EXPECT_EQ(lease->rateDollars, 940);
    ASSERT_FALSE(lease->quantities.empty());
    EXPECT_DOUBLE_EQ(lease->quantities[0].value, 1.9);
    EXPECT_EQ(linesOf(d, 2).at("lease"), -188000);  // the real 2.0 h
    EXPECT_TRUE(settledMoney(d, viewOf(d, "F2")).workings);
}

TEST(MoneyReset, LedgerIsOnlyFlightLines) {
    db::Database d = resetAirline();
    EXPECT_EQ(integer(d, "SELECT count(*) FROM ledger_line l LEFT JOIN flight_money_line f USING (ledger_line_id)"
                         " WHERE f.flight_id IS NULL"),
              0);

    // Each flight worked again here, from the same facts.
    const Rates r;
    Cents expected = 0;
    {  // F1: a delivery
        PriceInput in = base(FlightKind::Delivery, "737", "airliner", 162, 450, 146300, 94000);
        in.actualBlockHours = 1.5;
        in.fuelAddedLb = 10000;
        expected += pricePreview(in, r).totalCents;
    }
    {  // F2: accepted on the dispatch report, then settled
        PriceInput in = base(FlightKind::Passenger, "737", "airliner", 162, 450, 146300, 94000);
        in.cabins = {{"economy", 150}, {"business", 12}};
        in.cargoLb = 3000;
        in.planBlockS = 6840;
        in.planRampFuelLb = 15000;
        in.fuelOnRecordLb = 2000;
        expected += settleAccepted(pricePreview(in, r), 2.0, 13400, 4100).totalCents;
    }
    {  // F3: VIP
        PriceInput in = base(FlightKind::Vip, "737", "executive", 48, 450, 144000, 60000);
        in.cabins = {{"economy", 20}};
        in.actualBlockHours = 1.5;
        in.fuelAddedLb = 8000;
        expected += pricePreview(in, r).totalCents;
    }
    {  // F4: charter
        PriceInput in = base(FlightKind::Charter, "737", "executive", 48, 450, 144000, 60000);
        in.cabins = {{"economy", 20}};
        in.actualBlockHours = 1.25;
        in.fuelAddedLb = 5000;
        expected += pricePreview(in, r).totalCents;
    }
    {  // F5: the 777, since returned
        PriceInput in = base(FlightKind::Passenger, "777", "airliner", 370, 490, 554000, 400000);
        in.cabins = {{"first", 10}, {"business", 40}, {"economy", 300}};
        in.actualBlockHours = 100.0 / 60.0;
        in.fuelAddedLb = 25000;
        expected += pricePreview(in, r).totalCents;
    }
    EXPECT_EQ(cashCents(d), expected);
    Cents byFlight = 0;
    for (std::int64_t id = 1; id <= 5; ++id) byFlight += sum(linesOf(d, id));
    EXPECT_EQ(byFlight, expected);
}

TEST(MoneyReset, ReturnedAirplaneKeepsItsFlights) {
    db::Database d = resetAirline();
    EXPECT_FALSE(linesOf(d, 5).empty());
    EXPECT_EQ(integer(d, "SELECT hourly_lease_cents FROM airplane WHERE airplane_id = 3"), 400000);
}

TEST(MoneyReset, InstantDeliveryRowKept) {
    db::Database d = resetAirline();
    EXPECT_EQ(integer(d, "SELECT count(*) FROM instant_delivery"), 1);
    db::Statement fk(d, "PRAGMA foreign_key_check");
    EXPECT_FALSE(fk.next());
}

// Review Focus 2: an unknown type code would fail the migration (NOT NULL), and a frozen rate that drifted from its
// aircraft file would price the reset differently from new leases. At release, every shipped type agrees.
TEST(MoneyReset, FrozenLeaseRatesMatchAircraftFiles) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 15, &error)) << error;
    ASSERT_TRUE(d.exec("INSERT INTO airport (airport_id, icao_code, name, latitude, longitude, elevation_ft,"
                       " country_code, time_zone, longest_runway_ft) VALUES (1, 'AAAA', 'A', 0, 0, 0, 'US', 'UTC',"
                       " 10000)"));
    std::vector<std::string> notices;
    const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", &notices);
    ASSERT_EQ(catalog.types.size(), 6u) << kReleaseCheck;
    ASSERT_TRUE(syncCatalogTypes(d, catalog, &error)) << error;
    int n = 0;
    for (const CatalogType& t : catalog.types) {
        ++n;
        ASSERT_TRUE(d.exec(std::format(
            "INSERT INTO airplane (registration, aircraft_type_id, airframe_name, simbrief_airframe_id, leased_on,"
            " monthly_lease_cents, location_airport_id, fuel_on_board_lb, awaiting_delivery)"
            " SELECT 'N{}', aircraft_type_id, 'x{}', 's{}', '2026-11-22', 100000, 1, 0, 0 FROM aircraft_type"
            " WHERE code = '{}'",
            n, n, n, t.code)));
    }
    ASSERT_TRUE(migrateAirlineDatabase(d, &error)) << error;
    for (const CatalogType& t : catalog.types) {
        db::Statement q(d, "SELECT a.hourly_lease_cents FROM airplane a JOIN layout l USING (layout_id)"
                           " JOIN aircraft_type t USING (aircraft_type_id) WHERE t.code = ?");
        q.bind(1, t.code);
        ASSERT_TRUE(q.next()) << t.code;
        EXPECT_EQ(q.integer(0), t.hourlyLeaseCents) << t.code << ": " << kReleaseCheck;
    }
}

// Run by hand on a copy of Dave's airline (never the file itself): set BLOCKTIME_RESET_DB to the copy, then
// blocktime-tests --gtest_also_run_disabled_tests --gtest_filter=MoneyReset.DISABLED_DavesAirlineCopy
TEST(MoneyReset, DISABLED_DavesAirlineCopy) {
    // _wdupenv_s, as EventLog::defaultDir does: getenv is deprecated under MSVC (C4996).
    wchar_t* env = nullptr;
    std::size_t len = 0;
    fs::path file;
    if (_wdupenv_s(&env, &len, L"BLOCKTIME_RESET_DB") == 0 && env != nullptr) {
        file = env;
        std::free(env);
    }
    if (file.empty()) GTEST_SKIP() << "BLOCKTIME_RESET_DB isn't set";
    AirlineDbOpen opened = openAirlineDatabase(file);
    ASSERT_TRUE(opened.db.has_value()) << opened.error;
    db::Database& d = *opened.db;
    db::Statement q(d, "SELECT f.flight_id, f.kind, 'Ship ' || a.airplane_id, o.icao_code, p.icao_code,"
                       " (SELECT COALESCE(SUM(l.amount_cents), 0) FROM flight_money_line m JOIN ledger_line l"
                       "  USING (ledger_line_id) WHERE m.flight_id = f.flight_id)"
                       " FROM flight f JOIN airplane a USING (airplane_id) JOIN airport o ON o.airport_id ="
                       " f.origin_airport_id JOIN airport p ON p.airport_id = f.planned_destination_airport_id"
                       " ORDER BY f.flight_id");
    while (q.next()) {
        std::cout << std::format("{:>3}  {:<10} {:<7} {}-{}  {}\n", q.integer(0), q.text(1), q.text(2), q.text(3),
                                 q.text(4), formatMoneyFull(q.integer(5)));
    }
    std::cout << "Balance: " << formatMoneyFull(cashCents(d)) << "\n";
    for (const FlightView& f : listFlights(d)) {
        std::cout << f.logFlightId << " workings: " << (settledMoney(d, f).workings ? "yes" : "no") << "\n";
    }
}
