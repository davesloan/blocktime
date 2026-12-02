// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Milestone 18c, ships (docs/ships.md, D-304, D-305): migration 18, the layouts synced from the aircraft files, and a
// SimBrief profile per layout shared by its ships.

#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "airline_db.h"
#include "airline_queries.h"
#include "catalog.h"
#include "layouts.h"
#include "leasing.h"
#include "logbook.h"
#include "planned_flight.h"
#include "ship_name.h"
#include "test_airline.h"

using namespace blocktime;
namespace fs = std::filesystem;

namespace {

std::int64_t count(db::Database& db, const std::string& sql) {
    db::Statement q(db, sql);
    EXPECT_TRUE(q.next()) << sql << ": " << q.error();
    return q.integer(0);
}

Catalog shipped() { return loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr); }

// Schema 17 with five airplanes: 1 a returned BBJ2 VIP with its SimBrief row, 2 a leased 777-300ER Standard, 3 a
// returned and 4 a leased 737-800 All-economy, 5 a leased 737-800 Two-class; a flight on airplane 1; the 737-600 type.
db::Database schema17Airline() {
    db::Database d = db::Database::openInMemory();
    std::string error;
    EXPECT_TRUE(migrateAirlineDatabaseTo(d, 17, &error)) << error;
    EXPECT_TRUE(d.exec(
        "INSERT INTO airport (airport_id, icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
        "  longest_runway_ft) VALUES (1, 'KBFI', 'Boeing Field', 47.53, -122.30, 21, 'US', 'America/Los_Angeles', 10007),"
        "  (2, 'KSAN', 'San Diego', 32.73, -117.19, 17, 'US', 'America/Los_Angeles', 9401);"
        "INSERT INTO aircraft_type (aircraft_type_id, code, family, role, turnaround_min, cruise_speed_kt, sim_folder)"
        "  VALUES (1, '737-800 BBJ2', '737', 'executive', 35, 450, 'PMDG 737-800BBJ2'),"
        "  (2, '777-300ER', '777', 'airliner', 60, 490, 'PMDG 777-300ER'),"
        "  (3, '737-800', '737', 'airliner', 40, 450, 'PMDG 737-800'),"
        "  (4, '737-600', '737', 'airliner', 35, 450, 'PMDG 737-600');"
        "INSERT INTO airplane (airplane_id, registration, tail_number, aircraft_type_id, airframe_name,"
        "  simbrief_airframe_id, leased_on, hourly_lease_cents, location_airport_id, fuel_on_board_lb,"
        "  awaiting_delivery, returned_on, return_reason, free_flight_number) VALUES"
        "  (1, 'N814SX', NULL, 1, '737-800 BBJ2 VIP', 'bbj_1', '2026-11-22', 60000, 2, 5000, 0, '2026-11-28',"
        "   'returned', NULL),"
        "  (2, 'N916SX', '916', 2, '777-300ER Standard', 'w_2', '2026-11-23', 400000, 1, 60000, 0, NULL, NULL, '916'),"
        "  (3, 'N781CR', NULL, 3, '737-800 All-economy', 'e_3', '2026-11-24', 94000, 1, 0, 0, '2026-11-29',"
        "   'returned', NULL),"
        "  (4, 'N782CR', NULL, 3, '737-800 All-economy', 'e_4', '2026-11-29', 94000, 2, 7000, 0, NULL, NULL, NULL),"
        "  (5, 'N800CR', NULL, 3, '737-800 Two-class', 'p_5', '2026-11-30', 94000, 1, 6000, 0, NULL, NULL, NULL);"
        "INSERT INTO airplane_cabin (airplane_id, cabin_class, seats) VALUES (1, 'business', 48),"
        "  (2, 'first', 12), (2, 'business', 42), (2, 'economy', 316), (3, 'economy', 184), (4, 'economy', 184),"
        "  (5, 'first', 12), (5, 'economy', 148);"
        "INSERT INTO airplane_hold (airplane_id, hold, max_lb, ratio) VALUES (1, 'forward', 7842, 4),"
        "  (1, 'aft', 9803, 5), (2, 'forward', 45000, 9), (2, 'aft', 37020, 7), (3, 'forward', 7500, 4),"
        "  (3, 'aft', 9500, 5), (4, 'forward', 7700, 4), (4, 'aft', 9300, 5), (5, 'forward', 7846, 4), (5, 'aft', 9799, 5);"
        "INSERT INTO airplane_limits (airplane_id, min_runway_ft, mlw_lb, passenger_weight_lb, bag_weight_lb,"
        "  max_payload_lb) VALUES (1, 7000, 146300, 190, 55, 36113), (2, 9000, 554000, 190, 55, 154000),"
        "  (3, 6500, 146300, 190, 55, 46000), (4, 6500, 146300, 175, 50, 46500), (5, 6500, 146300, 190, 55, 46700);"
        "INSERT INTO airplane_simbrief (airplane_id, read_at, base_type, max_passengers, empty_weight_lb, mzfw_lb,"
        "  mtow_lb, max_fuel_lb, max_cargo_lb) VALUES"
        "  (1, '2026-11-22T00:00:00Z', 'BBJ2', 48, 102187, 138300, 174700, 69986, 17645),"
        "  (2, '2026-11-23T00:00:00Z', 'B77W', 370, 370000, 524000, 775000, 320863, 82020),"
        "  (3, '2026-11-24T00:00:00Z', 'B738', 184, 92300, 138300, 174200, 46063, 17000),"
        "  (4, '2026-11-29T00:00:00Z', 'B738', 184, 91800, 138300, 174200, 46063, 17000),"
        "  (5, '2026-11-30T00:00:00Z', 'B738', 160, 91600, 138300, 174200, 46063, 17645);"
        "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
        "  planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at,"
        "  block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb) VALUES ('f1', 1, '8', 'vip', 1, 2, 2,"
        "  0, 4100, '2026-11-23T00:00:00Z', '2026-11-23T01:00:00Z', '2026-11-23T03:00:00Z', 0, 20000, 5000);"));
    return d;
}

db::Database migratedFrom17() {
    db::Database d = schema17Airline();
    std::string error;
    EXPECT_TRUE(migrateAirlineDatabaseTo(d, 18, &error)) << error;
    return d;
}

// The test airline (Ship 1 BBJ2 VIP, Ship 2 737-800 Premium, both with their layout's profile) with KPAE added for
// the 777-300ER's factory, and a catalog to lease from.
class ShipsTest : public ::testing::Test {
protected:
    void SetUp() override {
        test::setUpTestAirline(db_);
        ASSERT_TRUE(db_.exec(
            "INSERT INTO airport (icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
            " longest_runway_ft) VALUES ('KPAE', 'Paine Field', 47.9063, -122.2815, 606, 'US', 'America/Los_Angeles',"
            " 9010)"));
    }

    LeaseRequest request(const char* layout, std::optional<SimbriefReading> reading) const {
        const CatalogAirframe* a = catalog_.airframe(layout);
        return {std::move(reading), a ? catalog_.type(a->typeCode) : nullptr, a, "", std::string("KBFI"),
                test::testAirlineConfig().foundedOn};
    }

    std::int64_t lease(const char* layout, std::optional<SimbriefReading> reading) {
        const LeaseResult r = leaseAirplane(db_, request(layout, std::move(reading)), Rates{}, 10);
        EXPECT_EQ(r.refusal, "");
        return r.airplaneId.value_or(0);
    }

    void plan(std::int64_t airplaneId) {
        NewPlannedFlight f;
        f.airplaneId = airplaneId;
        f.originIcao = "KBFI";
        f.destinationIcao = "KSAN";
        f.flightNumber = "1";
        f.plannedAt = "2026-11-23T10:00:00Z";
        f.fuelPriceCentsPer100Lb = 4100;
        std::string error;
        ASSERT_TRUE(createPlannedFlight(db_, f, &error)) << error;
    }

    db::Database db_ = db::Database::openInMemory();
    Catalog catalog_ = shipped();
};

}  // namespace

TEST(Ships, MigrationKeepsIdsAndSeedsProfiles) {
    db::Database d = migratedFrom17();
    EXPECT_EQ(d.userVersion(), 18);
    EXPECT_EQ(count(d, "SELECT COUNT(*) FROM airplane"), 5);
    EXPECT_EQ(count(d, "SELECT group_concat(airplane_id) = '1,2,3,4,5' FROM (SELECT airplane_id FROM airplane"
                       " ORDER BY airplane_id)"),
              1);
    EXPECT_EQ(count(d, "SELECT airplane_id FROM flight WHERE log_flight_id = 'f1'"), 1);
    EXPECT_EQ(count(d, "SELECT COUNT(*) FROM layout WHERE name = '737-800 Economy'"), 1);
    EXPECT_EQ(count(d, "SELECT COUNT(*) FROM layout WHERE name = '737-800 Premium'"), 1);
    EXPECT_EQ(count(d, "SELECT COUNT(*) FROM layout WHERE name IN ('737-800 Two-class', '737-800 All-economy')"), 0);
    EXPECT_EQ(count(d, "SELECT COUNT(*) FROM simbrief_profile"), 3);
    EXPECT_EQ(count(d, "SELECT COUNT(*) FROM simbrief_profile p JOIN layout l USING (layout_id)"
                       " WHERE l.name = '737-800 BBJ2 VIP'"),
              0);
    // The Economy's profile is airplane 4's (leased), not 3's (returned).
    db::Statement economy(d, "SELECT p.simbrief_airframe_id, p.passenger_weight_lb, p.empty_weight_lb FROM"
                             " simbrief_profile p JOIN layout l USING (layout_id) WHERE l.name = '737-800 Economy'");
    ASSERT_TRUE(economy.next());
    EXPECT_EQ(economy.text(0), "e_4");
    EXPECT_EQ(economy.integer(1), 175);
    EXPECT_EQ(economy.integer(2), 91800);
    // Every ship points at its layout, and the 777's cabins came with it.
    EXPECT_EQ(count(d, "SELECT COUNT(*) FROM airplane a JOIN layout l USING (layout_id) WHERE"
                       " (a.airplane_id IN (3, 4) AND l.name = '737-800 Economy') OR"
                       " (a.airplane_id = 5 AND l.name = '737-800 Premium') OR"
                       " (a.airplane_id = 2 AND l.name = '777-300ER Standard') OR"
                       " (a.airplane_id = 1 AND l.name = '737-800 BBJ2 VIP')"),
              5);
    EXPECT_EQ(count(d, "SELECT SUM(seats) FROM layout_cabin c JOIN layout l USING (layout_id)"
                       " WHERE l.name = '777-300ER Standard'"),
              370);
    db::Statement fk(d, "PRAGMA foreign_key_check");
    EXPECT_FALSE(fk.next());
    for (const char* gone : {"registration", "tail_number", "simbrief_airframe_id", "airframe_name", "aircraft_type_id"}) {
        EXPECT_EQ(count(d, std::string("SELECT COUNT(*) FROM pragma_table_info('airplane') WHERE name = '") + gone + "'"),
                  0)
            << gone;
    }
    for (const char* gone : {"airplane_cabin", "airplane_hold", "airplane_limits", "airplane_simbrief"}) {
        EXPECT_EQ(count(d, std::string("SELECT COUNT(*) FROM sqlite_schema WHERE name = '") + gone + "'"), 0) << gone;
    }
}

TEST(Ships, MigrationDrops737600WhenUnused) {
    db::Database d = migratedFrom17();
    EXPECT_EQ(count(d, "SELECT COUNT(*) FROM aircraft_type WHERE code = '737-600'"), 0);
    EXPECT_EQ(count(d, "SELECT COUNT(*) FROM aircraft_type"), 3);
}

TEST(Ships, MigrationThenSyncKeepsTheShips) {
    db::Database d = migratedFrom17();
    std::string error;
    const Catalog catalog = shipped();
    ASSERT_TRUE(syncCatalogTypes(d, catalog, &error)) << error;
    ASSERT_TRUE(syncCatalogLayouts(d, catalog, &error)) << error;
    // The files' cabins and shares replace the copied ones; the ships keep their layout.
    EXPECT_EQ(count(d, "SELECT SUM(seats) FROM layout_cabin c JOIN layout l USING (layout_id)"
                       " WHERE l.name = '737-800 Premium'"),
              160);
    const auto ship5 = loadFlightAirplane(d, 5);
    ASSERT_TRUE(ship5);
    EXPECT_EQ(ship5->layoutName, "737-800 Premium");
    EXPECT_EQ(ship5->simbriefAirframeId, "p_5");
    EXPECT_EQ(ship5->limits.maxPayloadLb, 138300 - 91600);
}

TEST(Ships, SyncKeepsLayoutsInUse) {
    db::Database d = migratedFrom17();
    std::string error;
    Catalog catalog = shipped();
    // The BBJ2's file is gone, but returned Ship 1 is still on its layout.
    std::erase_if(catalog.airframes, [](const CatalogAirframe& a) { return a.name == "737-800 BBJ2 VIP"; });
    ASSERT_TRUE(syncCatalogTypes(d, catalog, &error)) << error;
    EXPECT_TRUE(syncCatalogLayouts(d, catalog, &error)) << error;
    EXPECT_EQ(count(d, "SELECT COUNT(*) FROM layout WHERE name = '737-800 BBJ2 VIP'"), 1);
    EXPECT_EQ(count(d, "SELECT SUM(seats) FROM layout_cabin c JOIN layout l USING (layout_id)"
                       " WHERE l.name = '737-800 BBJ2 VIP'"),
              48);
}

TEST_F(ShipsTest, FirstLeaseWritesTheProfile) {
    const auto id = layoutId(db_, "777-300ER Standard");
    ASSERT_TRUE(id);
    EXPECT_FALSE(layoutHasProfile(db_, *id));
    const std::int64_t a = lease("777-300ER Standard", test::test77wReading());
    EXPECT_TRUE(layoutHasProfile(db_, *id));
    const std::int64_t b = lease("777-300ER Standard", std::nullopt);
    EXPECT_EQ(b, a + 1);
    const auto first = loadFlightAirplane(db_, a), second = loadFlightAirplane(db_, b);
    ASSERT_TRUE(first && second);
    EXPECT_EQ(first->limits.maxPayloadLb, 524000 - 370000);
    EXPECT_EQ(second->limits.maxPayloadLb, first->limits.maxPayloadLb);
    EXPECT_EQ(second->simbriefAirframeId, "test_77w");
    EXPECT_EQ(second->holds.size(), first->holds.size());
}

TEST_F(ShipsTest, SecondLeaseWithReadingIsRefused) {
    lease("777-300ER Standard", test::test77wReading());
    EXPECT_EQ(leaseRefusal(db_, request("777-300ER Standard", test::test77wReading()), Rates{}, 10),
              "The 777-300ER Standard already has its SimBrief profile.");
}

TEST_F(ShipsTest, FirstLeaseWithoutReadingIsRefused) {
    EXPECT_EQ(leaseRefusal(db_, request("777-300ER Standard", std::nullopt), Rates{}, 10),
              "Drop the 777-300ER Standard's SimBrief profile screenshot first.");
}

TEST_F(ShipsTest, ProfileIdUsedByAnotherLayout) {
    SimbriefReading r = test::test738Reading();
    r.maxPassengers = 184;
    r.internalId = "730097_1";
    lease("737-800 Economy", r);
    SimbriefReading w = test::test77wReading();
    w.internalId = "730097_1";
    EXPECT_EQ(leaseRefusal(db_, request("777-300ER Standard", w), Rates{}, 10),
              "SimBrief airframe 730097_1 is already the 737-800 Economy's profile.");
}

TEST_F(ShipsTest, RereadUpdatesEveryShip) {
    const std::int64_t other = lease("737-800 Premium", std::nullopt);  // Ship 2's layout
    SimbriefReading r = test::test738Reading();
    r.bagWeightLb = 80;
    EXPECT_EQ(applyReread(db_, catalog_, test::k738Ship, r, "2026-11-27T10:00:00Z"), "");
    EXPECT_EQ(loadFlightAirplane(db_, test::k738Ship)->limits.bagWeightLb, 80);
    EXPECT_EQ(loadFlightAirplane(db_, other)->limits.bagWeightLb, 80);
}

TEST_F(ShipsTest, RereadRefusesWrongSeats) {
    SimbriefReading r = test::test738Reading();
    r.maxPassengers = 184;
    EXPECT_EQ(planReread(db_, catalog_, test::k738Ship, r).refusal,
              "SimBrief's Max Passengers is 184, but the 737-800 Premium has 160 seats.");
}

TEST_F(ShipsTest, RereadRefusedWhileLayoutHasPlannedFlight) {
    const std::int64_t b = lease("737-800 Premium", std::nullopt);
    plan(b);
    SimbriefReading r = test::test738Reading();
    r.bagWeightLb = 80;
    EXPECT_EQ(planReread(db_, catalog_, test::k738Ship, r).refusal,
              shipLabel(b) + " has a flight planned on this layout. Settle or cancel it first.");
    EXPECT_NE(applyReread(db_, catalog_, test::k738Ship, r, "2026-11-27T10:00:00Z"), "");
    EXPECT_EQ(loadFlightAirplane(db_, b)->limits.bagWeightLb, 55);
}

TEST_F(ShipsTest, LeasedShipWithoutProfile) {
    ASSERT_TRUE(db_.exec("DELETE FROM simbrief_profile WHERE layout_id ="
                         " (SELECT layout_id FROM airplane WHERE airplane_id = 2)"));
    EXPECT_FALSE(loadFlightAirplane(db_, test::k738Ship));
    EXPECT_EQ(flyRefusal(db_, test::k738Ship),
              "Ship 2 needs its layout's SimBrief profile: use New screenshot on the aircraft screen.");
    EXPECT_EQ(flyRefusal(db_, test::kBbjShip), "");
    for (const AirplaneView& a : listAirplanes(db_)) EXPECT_EQ(a.hasProfile, a.airplaneId != test::k738Ship);
    // New screenshot writes it again.
    EXPECT_EQ(applyReread(db_, catalog_, test::k738Ship, test::test738Reading(), "2026-11-27T10:00:00Z"), "");
    EXPECT_TRUE(loadFlightAirplane(db_, test::k738Ship));
}

TEST_F(ShipsTest, ReturnedShipKeepsItsNumber) {
    ASSERT_EQ(returnAirplane(db_, test::k738Ship, test::testAirlineConfig().foundedOn), "");
    const std::int64_t next = lease("737-800 Premium", std::nullopt);
    EXPECT_EQ(next, 3);
}

TEST(AirlineDb, Schema18ForeignKeysIndexed) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabase(d, &error)) << error;
    for (const char* table : {"layout", "layout_cabin", "layout_hold", "simbrief_profile", "airplane"}) {
        db::Statement fks(d, std::string("SELECT \"from\" FROM pragma_foreign_key_list('") + table + "')");
        int n = 0;
        while (fks.next()) {
            ++n;
            const std::string column = fks.text(0);
            // An INTEGER PRIMARY KEY is the rowid: its own index.
            db::Statement rowid(d, std::string("SELECT 1 FROM pragma_table_info('") + table +
                                       "') WHERE name = ? AND pk = 1 AND type = 'INTEGER'");
            rowid.bind(1, std::string_view(column));
            if (rowid.next()) continue;
            db::Statement indexed(d, std::string("SELECT COUNT(*) FROM pragma_index_list('") + table +
                                         "') il JOIN pragma_index_info(il.name) ii WHERE ii.seqno = 0 AND ii.name = ?");
            indexed.bind(1, std::string_view(column));
            ASSERT_TRUE(indexed.next());
            EXPECT_GT(indexed.integer(0), 0) << table << "." << column;
        }
        EXPECT_GT(n, 0) << table;
    }
}

// Run by hand on a copy of Dave's airline at schema 17 (never the file itself): set BLOCKTIME_SHIPS_DB to the copy, then
// blocktime-tests --gtest_also_run_disabled_tests --gtest_filter=Ships.DISABLED_DavesAirlineCopy
// Its expectations are Dave's airline on 1 Dec 2026 (milestone 18c's plan).
TEST(Ships, DISABLED_DavesAirlineCopy) {
    // _wdupenv_s, as EventLog::defaultDir does: getenv is deprecated under MSVC (C4996).
    wchar_t* env = nullptr;
    std::size_t len = 0;
    std::filesystem::path file;
    if (_wdupenv_s(&env, &len, L"BLOCKTIME_SHIPS_DB") == 0 && env != nullptr) {
        file = env;
        std::free(env);
    }
    if (file.empty()) GTEST_SKIP() << "BLOCKTIME_SHIPS_DB isn't set";
    // Never Dave's own airline: only a copy, outside %LOCALAPPDATA%\BlockTime and BlockTime-dev.
    const std::string folder = std::filesystem::absolute(file).parent_path().filename().string();
    ASSERT_NE(folder, "BlockTime") << "point BLOCKTIME_SHIPS_DB at a copy";
    ASSERT_NE(folder, "BlockTime-dev") << "point BLOCKTIME_SHIPS_DB at a copy";

    std::int64_t cashBefore = 0;
    {
        std::string error;
        auto before = db::Database::open(file, &error);
        ASSERT_TRUE(before.has_value()) << error;
        ASSERT_EQ(before->userVersion(), 17) << "a copy made before 0.25.0's first start";
        cashBefore = cashCents(*before);
    }
    AirlineDbOpen opened = openAirlineDatabase(file);
    ASSERT_TRUE(opened.db.has_value()) << opened.error;
    db::Database& d = *opened.db;
    std::string error;
    const Catalog catalog = shipped();
    ASSERT_TRUE(syncCatalogTypes(d, catalog, &error)) << error;  // as at start
    ASSERT_TRUE(syncCatalogLayouts(d, catalog, &error)) << error;
    EXPECT_EQ(d.userVersion(), kAirlineSchemaVersion);

    db::Statement ships(d, "SELECT a.airplane_id, (SELECT COUNT(*) FROM flight f WHERE f.airplane_id = a.airplane_id)"
                           " FROM airplane a ORDER BY a.airplane_id");
    std::vector<std::pair<std::int64_t, std::int64_t>> counts;
    while (ships.next()) counts.emplace_back(ships.integer(0), ships.integer(1));
    EXPECT_EQ(counts, (std::vector<std::pair<std::int64_t, std::int64_t>>{
                          {1, 6}, {2, 2}, {3, 1}, {4, 2}, {5, 0}, {6, 2}, {7, 2}}));

    db::Statement leased(d, "SELECT a.airplane_id, l.name FROM airplane a JOIN layout l USING (layout_id)"
                            " WHERE a.returned_on IS NULL ORDER BY a.airplane_id");
    std::vector<std::string> fleet;
    while (leased.next()) fleet.push_back(shipName(leased.integer(0), leased.text(1)));
    EXPECT_EQ(fleet, (std::vector<std::string>{"Ship 4 (737-800 Economy)", "Ship 6 (777-300ER Standard)",
                                               "Ship 7 (737-800 Premium)"}));

    db::Statement profiles(d, "SELECT simbrief_airframe_id FROM simbrief_profile ORDER BY simbrief_airframe_id");
    std::vector<std::string> ids;
    while (profiles.next()) ids.push_back(profiles.text(0));
    EXPECT_EQ(ids, (std::vector<std::string>{"730097_1795908815588", "730097_1795910862721", "730097_1796154664395"}));
    EXPECT_FALSE(layoutHasProfile(d, *layoutId(d, "737-800 BBJ2 VIP")));

    const auto logbook = readLogbook(d);
    ASSERT_TRUE(logbook && logbook->longest);
    EXPECT_EQ(logbook->longest->airplaneId, 2);
    EXPECT_EQ(shipName(logbook->longest->airplaneId, logbook->longest->layoutName), "Ship 2 (777-300ER Standard)");
    EXPECT_EQ(cashCents(d), cashBefore);
    db::Statement fk(d, "PRAGMA foreign_key_check");
    EXPECT_FALSE(fk.next());
}
