// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "airline_db.h"
#include "sqlite_db.h"

using namespace blocktime;
namespace fs = std::filesystem;

namespace {

db::Database migrated() {
    db::Database d = db::Database::openInMemory();
    std::string error;
    EXPECT_TRUE(migrateAirlineDatabase(d, &error)) << error;
    return d;
}

bool hasTable(db::Database& d, const char* name);

// One airport, type and airplane (and a fleet before migration 11, a layout from 18), so rows that point at them
// can be inserted.
void addParents(db::Database& d) {
    ASSERT_TRUE(d.exec(
        "INSERT INTO airport (airport_id, icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
        "  longest_runway_ft) VALUES (1, 'KBFI', 'Boeing Field', 47.53, -122.30, 21, 'US', 'America/Los_Angeles', 10007);"
        "INSERT INTO aircraft_type (aircraft_type_id, code, family, role, turnaround_min, cruise_speed_kt)"
        "  VALUES (1, '737-800 BBJ2', '737', 'executive', 35, 450);"));
    if (hasTable(d, "layout")) {  // schema 18: a ship keeps only its own state (D-304)
        ASSERT_TRUE(d.exec(
            "INSERT INTO layout (layout_id, aircraft_type_id, name) VALUES (1, 1, '737-800 BBJ2 VIP');"
            "INSERT INTO airplane (airplane_id, layout_id, leased_on, hourly_lease_cents, location_airport_id,"
            "  fuel_on_board_lb, awaiting_delivery) VALUES (1, 1, '2026-11-22', 60000, 1, 0, 1);"));
    } else if (hasTable(d, "fleet")) {
        ASSERT_TRUE(d.exec(
            "INSERT INTO fleet (fleet_id, name) VALUES (1, 'Executive');"
            "INSERT INTO airplane (airplane_id, registration, aircraft_type_id, fleet_id, airframe_name,"
            "  simbrief_airframe_id, leased_on, monthly_lease_cents, location_airport_id, fuel_on_board_lb,"
            "  awaiting_delivery) VALUES (1, 'N814SX', 1, 1, '737-800 BBJ2 VIP', '730097_1', '2026-11-22', 90000000, 1, 0, 1);"));
    } else {
        // Schema 16 charges the lease by the block hour (D-284); 60,000 cents fits either column's CHECK.
        db::Statement hourly(d, "SELECT 1 FROM pragma_table_info('airplane') WHERE name = 'hourly_lease_cents'");
        const std::string lease = hourly.next() ? "hourly_lease_cents" : "monthly_lease_cents";
        ASSERT_TRUE(d.exec(
            "INSERT INTO airplane (airplane_id, registration, aircraft_type_id, airframe_name,"
            "  simbrief_airframe_id, leased_on, " + lease + ", location_airport_id, fuel_on_board_lb,"
            "  awaiting_delivery) VALUES (1, 'N814SX', 1, '737-800 BBJ2 VIP', '730097_1', '2026-11-22', 60000, 1, 0, 1);"));
    }
}

bool hasTable(db::Database& d, const char* name) {
    db::Statement q(d, "SELECT 1 FROM sqlite_schema WHERE type = 'table' AND name = ?");
    q.bind(1, std::string_view(name));
    return q.next();
}

std::string queryPlan(db::Database& d, const std::string& sql) {
    db::Statement q(d, "EXPLAIN QUERY PLAN " + sql);
    std::string plan;
    while (q.next()) plan += q.text(3) + "\n";
    EXPECT_EQ(q.error(), "");
    return plan;
}

class AirlineDbFiles : public ::testing::Test {
protected:
    void SetUp() override {
        dir_ = fs::temp_directory_path() /
               ("blocktime-test-" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()));
        fs::remove_all(dir_);
        fs::create_directories(dir_);
    }
    void TearDown() override { fs::remove_all(dir_); }
    fs::path dir_;
};

}  // namespace

TEST(AirlineDb, EmptyDatabaseMigratesTo20) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    EXPECT_TRUE(migrateAirlineDatabase(d, &error)) << error;
    EXPECT_EQ(d.userVersion(), 20);
    EXPECT_EQ(kAirlineSchemaVersion, 20);
    for (const char* table : {"accepted_breakdown", "accepted_line", "accepted_line_quantity",
                              "planned_flight_acceptance", "flight_acceptance", "flight_track",
                              "flight_track_point", "layout", "layout_cabin", "layout_hold", "simbrief_profile"}) {
        EXPECT_TRUE(hasTable(d, table)) << table;
    }
}

TEST(AirlineDb, ForeignKeysAreOn) {
    db::Database d = migrated();
    db::Statement q(d, "PRAGMA foreign_keys");
    ASSERT_TRUE(q.next());
    EXPECT_EQ(q.integer(0), 1);
}

TEST(AirlineDb, MigratingTwiceIsANoOp) {
    db::Database d = migrated();
    std::string error;
    EXPECT_TRUE(migrateAirlineDatabase(d, &error)) << error;
    EXPECT_EQ(d.userVersion(), kAirlineSchemaVersion);
}

TEST(AirlineDb, NewerSchemaIsRefused) {  // one above kAirlineSchemaVersion
    db::Database d = db::Database::openInMemory();
    ASSERT_TRUE(d.exec("PRAGMA user_version = " + std::to_string(kAirlineSchemaVersion + 1)));
    std::string error;
    EXPECT_FALSE(migrateAirlineDatabase(d, &error));
    EXPECT_NE(error.find("newer BlockTime"), std::string::npos) << error;
}

TEST_F(AirlineDbFiles, TestSchemaIsSetAside) {
    const fs::path file = dir_ / "blocktime.db";
    {
        std::string error;
        auto old = db::Database::open(file, &error);
        ASSERT_TRUE(old.has_value()) << error;
        ASSERT_TRUE(old->exec("CREATE TABLE airframes (registration TEXT PRIMARY KEY); PRAGMA user_version = 1;"));
    }
    AirlineDbOpen opened = openAirlineDatabase(file);
    ASSERT_TRUE(opened.db.has_value()) << opened.error;
    EXPECT_TRUE(opened.testSchemaSetAside);
    EXPECT_EQ(opened.db->userVersion(), kAirlineSchemaVersion);

    const fs::path aside = dir_ / "blocktime.test-schema.db";
    ASSERT_TRUE(fs::exists(aside));
    std::string error;
    auto old = db::Database::open(aside, &error);
    ASSERT_TRUE(old.has_value()) << error;
    db::Statement q(*old, "SELECT COUNT(*) FROM sqlite_schema WHERE name = 'airframes'");
    ASSERT_TRUE(q.next());
    EXPECT_EQ(q.integer(0), 1);
}

TEST_F(AirlineDbFiles, NewFileIsNotSetAside) {
    AirlineDbOpen opened = openAirlineDatabase(dir_ / "blocktime.db");
    ASSERT_TRUE(opened.db.has_value()) << opened.error;
    EXPECT_FALSE(opened.testSchemaSetAside);
    EXPECT_EQ(opened.db->userVersion(), kAirlineSchemaVersion);
}

// A pending migration on an existing airline first copies it aside, so a bad migration can be undone (review 1.5).
TEST_F(AirlineDbFiles, BacksUpBeforeMigrating) {
    const fs::path file = dir_ / "blocktime.db";
    {
        std::string error;
        auto old = db::Database::open(file, &error);
        ASSERT_TRUE(old.has_value()) << error;
        ASSERT_TRUE(migrateAirlineDatabaseTo(*old, kAirlineSchemaVersion - 1, &error)) << error;
    }
    AirlineDbOpen opened = openAirlineDatabase(file);
    ASSERT_TRUE(opened.db.has_value()) << opened.error;
    EXPECT_EQ(opened.db->userVersion(), kAirlineSchemaVersion);
    const fs::path backup = dir_ / ("blocktime.before-schema-" + std::to_string(kAirlineSchemaVersion) + ".db");
    EXPECT_EQ(opened.backup, backup);
    ASSERT_TRUE(fs::exists(backup));
    std::string error;
    auto copy = db::Database::openReadOnly(backup, &error);
    ASSERT_TRUE(copy.has_value()) << error;
    EXPECT_EQ(copy->userVersion(), kAirlineSchemaVersion - 1);
}

TEST_F(AirlineDbFiles, NoBackupWhenNothingIsPending) {
    const fs::path file = dir_ / "blocktime.db";
    ASSERT_TRUE(openAirlineDatabase(file).db.has_value());  // a new airline: nothing to back up
    AirlineDbOpen again = openAirlineDatabase(file);
    ASSERT_TRUE(again.db.has_value()) << again.error;
    EXPECT_TRUE(again.backup.empty());
    for (const auto& entry : fs::directory_iterator(dir_)) {
        EXPECT_EQ(entry.path().filename().string().find("before-schema"), std::string::npos);
    }
}

TEST(AirlineDb, ChecksRejectBadRows) {
    db::Database d = migrated();
    addParents(d);
    // Each statement breaks exactly one rule.
    EXPECT_FALSE(d.exec("INSERT INTO ledger_line (category, posted_at, amount_cents)"
                        " VALUES ('lease', '2026-11-22T00:00:00Z', 250)"));
    EXPECT_FALSE(d.exec("INSERT INTO ledger_line (category, posted_at, amount_cents)"
                        " VALUES ('lease', '2026-11-22 10:00:00', -500)"));
    EXPECT_FALSE(d.exec("INSERT INTO aircraft_type (code, family, role, turnaround_min, cruise_speed_kt)"
                        " VALUES ('747-400', '747', 'airliner', 60, 490)"));
    EXPECT_FALSE(d.exec("UPDATE airplane SET return_reason = 'unpaid' WHERE airplane_id = 1"));
    EXPECT_FALSE(d.exec("INSERT INTO ledger_line (category, posted_at, amount_cents)"
                        " VALUES ('opening_cash', '2026-11-23T00:00:00Z', 500000000)"));  // gone (D-288)
    // And a valid row of each kind goes in, so the failures above are the rules, not a broken table.
    EXPECT_TRUE(d.exec("INSERT INTO ledger_line (category, posted_at, amount_cents)"
                       " VALUES ('lease', '2026-11-22T00:00:00Z', -90000000)"));
    EXPECT_TRUE(d.exec("UPDATE airplane SET returned_on = '2026-12-22', return_reason = 'unpaid' WHERE airplane_id = 1"));
}

TEST(AirlineDb, QueryPlansUseIndexes) {
    db::Database d = migrated();
    for (const std::string sql : {
             "SELECT airplane_id FROM airplane WHERE location_airport_id = 1",
             "SELECT ledger_line_id FROM ledger_line ORDER BY posted_at DESC",
             "SELECT SUM(amount_cents) FROM ledger_line WHERE posted_at <= '2026-11-22T00:00:00Z'",
             "SELECT planned_flight_id FROM planned_flight WHERE destination_airport_id = 1",
             "SELECT planned_flight_id FROM planned_flight WHERE origin_airport_id = 1",
             "SELECT flight_id FROM flight WHERE airplane_id = 1",
             "SELECT flight_id FROM flight WHERE origin_airport_id = 1",
             "SELECT flight_id FROM flight WHERE planned_destination_airport_id = 1",
             "SELECT flight_id FROM flight WHERE arrival_airport_id = 1",
             "SELECT flight_id FROM flight ORDER BY block_in_at DESC",
             "SELECT ledger_line_id FROM flight_money_line WHERE flight_id = 1",
             "SELECT passengers FROM flight_cabin WHERE flight_id = 1",
             "SELECT phase, started_at FROM flight_phase WHERE flight_id = 1 ORDER BY seq",
             "SELECT service FROM flight_service WHERE flight_id = 1",
             "SELECT part, value FROM flight_check_value WHERE flight_id = 1",
             "SELECT part, reason FROM flight_check_skip WHERE flight_id = 1",
             "SELECT flight_id FROM flight_check_value WHERE part = 'taxi_max_kt'",
             "SELECT flight_id FROM flight_check_skip WHERE part = 'taxi_max_kt'",
             "SELECT flight_id FROM flight_check_skip WHERE reason = 'no_atis'",
             "SELECT text FROM flight_review_item WHERE flight_id = 1 ORDER BY seq",
             "SELECT flight_id FROM flight WHERE kind = 'vip'",
             "SELECT planned_flight_id FROM planned_flight WHERE kind = 'vip'",
             "SELECT airplane_id FROM airplane WHERE return_reason = 'unpaid'",
             "SELECT airplane_id FROM airplane WHERE layout_id = 1",
             "SELECT layout_id FROM simbrief_profile WHERE simbrief_airframe_id = '1_1'",
             "SELECT instant_delivery_id FROM instant_delivery WHERE from_airport_id = 1",
             "SELECT instant_delivery_id FROM instant_delivery WHERE to_airport_id = 1",
             "SELECT position, cents FROM accepted_line WHERE accepted_breakdown_id = 1 ORDER BY position",
             "SELECT value FROM accepted_line_quantity WHERE accepted_breakdown_id = 1 AND position = 0"
             " ORDER BY quantity_position",
             "SELECT 1 FROM accepted_line WHERE category = 'fuel'",
         }) {
        const std::string plan = queryPlan(d, sql);
        EXPECT_NE(plan.find("USING"), std::string::npos) << sql << "\n" << plan;
        EXPECT_NE(plan.find("INDEX"), std::string::npos) << sql << "\n" << plan;
        EXPECT_EQ(plan.find("TEMP B-TREE"), std::string::npos) << sql << "\n" << plan;
    }
}

TEST(AirlineDb, AcceptanceLookupsUseKeys) {
    db::Database d = migrated();
    for (const std::string sql : {
             "SELECT accepted_breakdown_id FROM planned_flight_acceptance WHERE planned_flight_id = 1",
             "SELECT accepted_breakdown_id FROM flight_acceptance WHERE flight_id = 1",
             "SELECT planned_flight_id FROM planned_flight_acceptance WHERE accepted_breakdown_id = 1",
         }) {
        const std::string plan = queryPlan(d, sql);
        EXPECT_TRUE(plan.find("PRIMARY KEY") != std::string::npos || plan.find("INDEX") != std::string::npos)
            << sql << "\n" << plan;
        EXPECT_EQ(plan.find("SCAN"), std::string::npos) << sql << "\n" << plan;
    }
}

TEST_F(AirlineDbFiles, BusyTimeoutIsSet) {
    std::string error;
    auto d = db::Database::open(dir_ / "x.db", &error);
    ASSERT_TRUE(d.has_value()) << error;
    db::Statement q(*d, "PRAGMA busy_timeout");
    ASSERT_TRUE(q.next());
    EXPECT_EQ(q.integer(0), 5000);
}

// The replay opens the airline read-only (D-175): reads work, writes are refused by SQLite.
TEST_F(AirlineDbFiles, ReadOnlyRefusesWrites) {
    const fs::path file = dir_ / "blocktime.db";
    {
        AirlineDbOpen made = openAirlineDatabase(file);
        ASSERT_TRUE(made.db.has_value()) << made.error;
    }
    std::string error;
    auto ro = db::Database::openReadOnly(file, &error);
    ASSERT_TRUE(ro.has_value()) << error;
    db::Statement q(*ro, "SELECT COUNT(*) FROM airport");
    EXPECT_TRUE(q.next()) << q.error();
    EXPECT_FALSE(ro->exec("INSERT INTO ledger_line (category, posted_at, amount_cents)"
                          " VALUES ('lease', '2026-11-22T00:00:00Z', -500)"));
    db::Statement fk(*ro, "PRAGMA foreign_keys");
    ASSERT_TRUE(fk.next());
    EXPECT_EQ(fk.integer(0), 1);
}

TEST_F(AirlineDbFiles, ClobberedVersionOfARealAirlineIsRestored) {
    const fs::path file = dir_ / "blocktime.db";
    {
        // Only BlockTime 0.4 clobbered the version, and only schema-2 files existed then.
        std::string error;
        auto opened = db::Database::open(file, &error);
        ASSERT_TRUE(opened.has_value()) << error;
        ASSERT_TRUE(migrateAirlineDatabaseTo(*opened, 2, &error)) << error;
        ASSERT_TRUE(opened->exec("INSERT INTO airport (icao_code, name, latitude, longitude, elevation_ft,"
                                 " country_code, time_zone, longest_runway_ft) VALUES ('KBFI', 'Boeing Field', 47.53,"
                                 " -122.30, 21, 'US', 'America/Los_Angeles', 10007)"));
        // What BlockTime 0.4 and older did to any blocktime.db it opened (D-061's FleetStore).
        ASSERT_TRUE(opened->exec("CREATE TABLE IF NOT EXISTS airframes (registration TEXT PRIMARY KEY);"
                                    "PRAGMA user_version = 1;"));
    }
    AirlineDbOpen again = openAirlineDatabase(file);
    ASSERT_TRUE(again.db.has_value()) << again.error;
    EXPECT_FALSE(again.testSchemaSetAside);
    EXPECT_TRUE(again.versionRestored);
    EXPECT_EQ(again.db->userVersion(), kAirlineSchemaVersion);
    EXPECT_FALSE(fs::exists(dir_ / "blocktime.test-schema.db"));
    db::Statement q(*again.db, "SELECT COUNT(*) FROM airport");  // the data survived (the ledger is reset, D-288)
    ASSERT_TRUE(q.next());
    EXPECT_EQ(q.integer(0), 1);
}

TEST(AirlineDb, Version2DatabaseMigratesTo3) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 2, &error)) << error;
    ASSERT_EQ(d.userVersion(), 2);
    EXPECT_FALSE(hasTable(d, "airplane_limits"));
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 3, &error)) << error;
    EXPECT_EQ(d.userVersion(), 3);
    EXPECT_TRUE(hasTable(d, "airplane_limits"));
}

TEST_F(AirlineDbFiles, RestoredVersionStillGetsMigrations3And4) {
    const fs::path file = dir_ / "blocktime.db";
    {
        std::string error;
        auto d = db::Database::open(file, &error);
        ASSERT_TRUE(d.has_value()) << error;
        ASSERT_TRUE(migrateAirlineDatabaseTo(*d, 2, &error)) << error;
        // A milestone 4 airline whose version BlockTime 0.4 set back to 1.
        ASSERT_TRUE(d->exec("PRAGMA user_version = 1"));
    }
    AirlineDbOpen opened = openAirlineDatabase(file);
    ASSERT_TRUE(opened.db.has_value()) << opened.error;
    EXPECT_TRUE(opened.versionRestored);
    EXPECT_EQ(opened.db->userVersion(), kAirlineSchemaVersion);
    EXPECT_TRUE(hasTable(*opened.db, "planned_flight"));
    EXPECT_TRUE(hasTable(*opened.db, "flight"));
}

TEST(AirlineDb, PlannedFlightChecks) {
    db::Database d = migrated();
    addParents(d);
    ASSERT_TRUE(d.exec(
        "INSERT INTO airport (airport_id, icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
        "  longest_runway_ft) VALUES (2, 'KSAN', 'San Diego', 32.73, -117.19, 17, 'US', 'America/Los_Angeles', 9401)"));
    const auto insert = [&](const std::string& kind, int cargo, int dest, const std::string& number) {
        return d.exec("INSERT INTO planned_flight (airplane_id, origin_airport_id, destination_airport_id, flight_number,"
                      " kind, cargo_lb, fuel_price_cents_per_100lb, planned_at) VALUES (1, 1, " +
                      std::to_string(dest) + ", '" + number + "', '" + kind + "', " + std::to_string(cargo) +
                      ", 4100, '2026-11-23T14:00:00Z')");
    };
    EXPECT_FALSE(insert("vip", 500, 2, "101"));
    EXPECT_FALSE(insert("vip", 0, 1, "101"));
    EXPECT_FALSE(insert("vip", 0, 2, "A1"));
    EXPECT_FALSE(insert("vip", 0, 2, "10101"));
    EXPECT_TRUE(insert("vip", 0, 2, "101"));
    EXPECT_FALSE(insert("vip", 0, 2, "102"));  // a second planned flight for the same airplane
}

TEST(AirlineDb, FreeFlightNumberIsUniqueDigits) {
    db::Database d = migrated();
    addParents(d);
    ASSERT_TRUE(d.exec(
        "INSERT INTO airplane (airplane_id, layout_id, leased_on, hourly_lease_cents, location_airport_id,"
        "  fuel_on_board_lb, awaiting_delivery) VALUES (2, 1, '2026-11-22', 60000, 1, 0, 1)"));
    EXPECT_FALSE(d.exec("UPDATE airplane SET free_flight_number = 'A1' WHERE airplane_id = 1"));
    EXPECT_FALSE(d.exec("UPDATE airplane SET free_flight_number = '12345' WHERE airplane_id = 1"));
    EXPECT_TRUE(d.exec("UPDATE airplane SET free_flight_number = '8' WHERE airplane_id = 1"));
    EXPECT_FALSE(d.exec("UPDATE airplane SET free_flight_number = '8' WHERE airplane_id = 2"));
    EXPECT_TRUE(d.exec("UPDATE airplane SET free_flight_number = '9' WHERE airplane_id = 2"));
}

TEST(AirlineDb, Version3DatabaseMigratesTo4) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 3, &error)) << error;
    ASSERT_EQ(d.userVersion(), 3);
    EXPECT_FALSE(hasTable(d, "flight"));
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 4, &error)) << error;
    EXPECT_EQ(d.userVersion(), 4);
    for (const char* table : {"flight", "flight_cabin", "flight_plan", "flight_money_line"}) {
        EXPECT_TRUE(hasTable(d, table)) << table;
    }
    db::Statement q(d, "SELECT sim_folder FROM aircraft_type");
    EXPECT_EQ(q.error(), "");
}

namespace {

// A second airport and one settled flight's worth of parents (KBFI 1, KSAN 2).
void addFlightParents(db::Database& d) {
    addParents(d);
    ASSERT_TRUE(d.exec(
        "INSERT INTO airport (airport_id, icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
        "  longest_runway_ft) VALUES (2, 'KSAN', 'San Diego', 32.73, -117.19, 17, 'US', 'America/Los_Angeles', 9401)"));
}

bool insertFlight(db::Database& d, const std::string& logId, const std::string& kind, const std::string& out,
                  const std::string& in, int fuelOut) {
    return d.exec(
        "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
        " planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at,"
        " block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb) VALUES ('" +
        logId + "', 1, '8', '" + kind + "', 1, 2, 2, 0, 4100, '2026-11-23T10:00:00Z', '" + out + "', '" + in +
        "', 0, " + std::to_string(fuelOut) + ", 9400)");
}

}  // namespace

TEST(AirlineDb, FlightChecks) {
    db::Database d = migrated();
    addFlightParents(d);
    const std::string out = "2026-11-23T10:30:05Z", in = "2026-11-23T13:20:41Z";
    EXPECT_FALSE(insertFlight(d, "a", "delivery", in, in, 20000));     // block in not after block out
    EXPECT_FALSE(insertFlight(d, "b", "delivery", in, out, 20000));
    EXPECT_FALSE(insertFlight(d, "c", "delivery", out, in, -1));       // negative fuel
    EXPECT_FALSE(insertFlight(d, "d", "ferry", out, in, 20000));       // not a kind
    EXPECT_FALSE(insertFlight(d, "", "delivery", out, in, 20000));     // no log id
    EXPECT_FALSE(insertFlight(d, "e", "delivery", "2026-11-23 10:30", in, 20000));  // not an instant
    EXPECT_TRUE(insertFlight(d, "2026-11-23T10:30:05.120Z", "delivery", out, in, 20000));
    EXPECT_FALSE(insertFlight(d, "2026-11-23T10:30:05.120Z", "delivery", out, in, 20000));  // the same log flight
    ASSERT_TRUE(d.exec("INSERT INTO ledger_line (ledger_line_id, category, posted_at, amount_cents)"
                       " VALUES (1, 'fuel', '2026-11-23T13:20:41Z', -820000)"));
    EXPECT_FALSE(d.exec("INSERT INTO flight_money_line (ledger_line_id, flight_id) VALUES (1, 99)"));
    EXPECT_TRUE(d.exec("INSERT INTO flight_money_line (ledger_line_id, flight_id) VALUES (1, 1)"));
    EXPECT_FALSE(d.exec("DELETE FROM flight WHERE flight_id = 1"));  // its money points at it
}

TEST(AirlineDb, Migration5Tables) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 4, &error)) << error;
    EXPECT_FALSE(hasTable(d, "flight_phase"));
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 5, &error)) << error;
    EXPECT_EQ(d.userVersion(), 5);
    EXPECT_TRUE(hasTable(d, "flight_phase"));
    EXPECT_TRUE(hasTable(d, "flight_service"));

    addFlightParents(d);
    ASSERT_TRUE(insertFlight(d, "2026-11-23T10:30:05.120Z", "delivery", "2026-11-23T10:30:05Z", "2026-11-23T13:20:41Z",
                             20000));
    const auto phase = [&](int seq, const std::string& p, const std::string& at) {
        return d.exec("INSERT INTO flight_phase (flight_id, seq, phase, started_at) VALUES (1, " +
                      std::to_string(seq) + ", '" + p + "', '" + at + "')");
    };
    EXPECT_TRUE(phase(0, "pushback", "2026-11-23T10:30:05Z"));
    EXPECT_FALSE(phase(0, "taxi_out", "2026-11-23T10:33:00Z"));  // the same seq
    EXPECT_FALSE(phase(1, "boarding", "2026-11-23T10:33:00Z"));  // not a phase
    EXPECT_FALSE(phase(1, "taxi_out", "2026-11-23 10:33"));       // not an instant
    EXPECT_FALSE(phase(-1, "taxi_out", "2026-11-23T10:33:00Z"));
    EXPECT_FALSE(d.exec("INSERT INTO flight_phase (flight_id, seq, phase, started_at)"
                        " VALUES (99, 0, 'pushback', '2026-11-23T10:30:05Z')"));  // no such flight

    const auto service = [&](const std::string& s, const std::string& from, const std::string& to) {
        return d.exec("INSERT INTO flight_service (flight_id, service, started_at, ended_at) VALUES (1, '" + s +
                      "', '" + from + "', '" + to + "')");
    };
    EXPECT_TRUE(service("refuelling", "2026-11-23T10:00:00Z", "2026-11-23T10:05:00Z"));
    EXPECT_TRUE(service("refuelling", "2026-11-23T10:10:00Z", "2026-11-23T10:12:00Z"));   // a second refuel
    EXPECT_FALSE(service("refuelling", "2026-11-23T10:10:00Z", "2026-11-23T10:13:00Z"));  // the same start
    EXPECT_FALSE(service("boarding", "2026-11-23T10:05:00Z", "2026-11-23T10:04:00Z"));    // ends before it starts
    EXPECT_FALSE(service("pushback", "2026-11-23T10:05:00Z", "2026-11-23T10:06:00Z"));    // not a stored service
    EXPECT_FALSE(service("boarding", "2026-11-23T10:05", "2026-11-23T10:06:00Z"));        // not an instant
}

TEST(AirlineDb, FlightLedgerCategoriesExist) {
    db::Database d = migrated();
    for (const char* code : {"economy_fares", "business_fares", "first_fares", "vip_fares", "charter", "cargo", "fuel",
                             "landing_fee", "gate", "handling", "ga_services", "atc", "catering", "cargo_handling",
                             "pilots", "flight_attendants", "maintenance"}) {
        db::Statement q(d, "SELECT label FROM ledger_category WHERE code = ?");
        q.bind(1, std::string_view(code));
        EXPECT_TRUE(q.next()) << code;
    }
}

TEST(AirlineDb, Migration6AddsParking) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 5, &error)) << error;
    addFlightParents(d);
    ASSERT_TRUE(insertFlight(d, "2026-11-23T10:30:05.120Z", "delivery", "2026-11-23T10:30:05Z", "2026-11-23T13:20:41Z",
                             20000));
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 6, &error)) << error;
    EXPECT_EQ(d.userVersion(), 6);
    db::Statement q(d, "SELECT origin_parking IS NULL AND arrival_parking IS NULL FROM flight");
    ASSERT_TRUE(q.next());
    EXPECT_EQ(q.integer(0), 1);  // flights from before 0.10.0 have no spot
    EXPECT_TRUE(d.exec("UPDATE flight SET origin_parking = 'Gate D14', arrival_parking = 'Parking 70'"));
    EXPECT_FALSE(d.exec("UPDATE flight SET arrival_parking = ''"));
}

TEST(AirlineDb, Migration7Tables) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 6, &error)) << error;
    EXPECT_FALSE(hasTable(d, "flight_debrief"));
    addFlightParents(d);
    ASSERT_TRUE(insertFlight(d, "2026-11-23T10:30:05.120Z", "delivery", "2026-11-23T10:30:05Z", "2026-11-23T13:20:41Z",
                             20000));
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 7, &error)) << error;
    for (const char* t : {"check_part", "check_skip_reason", "flight_debrief", "flight_check_value", "flight_check_skip",
                          "flight_landing", "flight_review", "flight_review_item"}) {
        EXPECT_TRUE(hasTable(d, t)) << t;
    }
    db::Statement parts(d, "SELECT COUNT(*) FROM check_part");
    ASSERT_TRUE(parts.next());
    EXPECT_EQ(parts.integer(0), 17);
    db::Statement reasons(d, "SELECT COUNT(*) FROM check_skip_reason");
    ASSERT_TRUE(reasons.next());
    EXPECT_EQ(reasons.integer(0), 5);

    EXPECT_FALSE(d.exec("INSERT INTO flight_debrief (flight_id, family) VALUES (1, '747')"));
    EXPECT_TRUE(d.exec("INSERT INTO flight_debrief (flight_id, family) VALUES (1, '737')"));
    EXPECT_FALSE(d.exec("INSERT INTO flight_debrief (flight_id, family) VALUES (99, '737')"));  // no such flight
    EXPECT_TRUE(d.exec("INSERT INTO flight_check_value (flight_id, part, value) VALUES (1, 'taxi_max_kt', 25)"));
    EXPECT_FALSE(d.exec("INSERT INTO flight_check_value (flight_id, part, value) VALUES (1, 'taxi_max_kt', 26)"));
    EXPECT_FALSE(d.exec("INSERT INTO flight_check_value (flight_id, part, value) VALUES (1, 'made_up', 1)"));
    EXPECT_TRUE(d.exec("INSERT INTO flight_check_skip (flight_id, part, reason) VALUES (1, 'std_late_s', 'no_marker')"));
    EXPECT_FALSE(d.exec("INSERT INTO flight_check_skip (flight_id, part, reason) VALUES (1, 'over_250_s', 'lazy')"));
    const auto landing = [&](const std::string& heading, const std::string& vref) {
        return d.exec("INSERT INTO flight_landing (flight_id, vs_fpm, g_hundredths, bounces, ias_kt, heading_true_deg,"
                      " wind_dir_deg, wind_kt, vref_kt) VALUES (1, 591, 147, 0, 125, " + heading + ", 330, 9, " + vref +
                      ")");
    };
    EXPECT_FALSE(landing("360", "125"));
    EXPECT_FALSE(landing("286", "0"));
    EXPECT_TRUE(landing("286", "NULL"));
    EXPECT_FALSE(d.exec("INSERT INTO flight_review (flight_id, summary, landing, atc, model, written_at)"
                        " VALUES (1, 'Good', '', '', '', '2026-11-24T00:55:00Z')"));  // no model
    EXPECT_TRUE(d.exec("INSERT INTO flight_review (flight_id, summary, landing, atc, model, written_at)"
                       " VALUES (1, 'Good', '', '', 'claude-opus-5-5', '2026-11-24T00:55:00Z')"));
    EXPECT_FALSE(d.exec("INSERT INTO flight_review_item (flight_id, seq, text) VALUES (1, 0, '')"));
    EXPECT_TRUE(d.exec("INSERT INTO flight_review_item (flight_id, seq, text) VALUES (1, 0, 'Beacon first')"));
}

TEST(AirlineDb, Migration8AddsTheApuParts) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 7, &error)) << error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 8, &error)) << error;
    EXPECT_EQ(d.userVersion(), 8);
    db::Statement q(d, "SELECT COUNT(*) FROM check_part WHERE code IN ('apu_on_after_transition_s',"
                       " 'apu_on_at_shutdown')");
    ASSERT_TRUE(q.next());
    EXPECT_EQ(q.integer(0), 2);
    db::Statement all(d, "SELECT COUNT(*) FROM check_part");
    ASSERT_TRUE(all.next());
    EXPECT_EQ(all.integer(0), 19);
}

TEST(AirlineDb, Migration9AddsCity) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 8, &error)) << error;
    ASSERT_TRUE(d.exec("INSERT INTO airport (icao_code, name, latitude, longitude, elevation_ft, country_code,"
                       " time_zone, longest_runway_ft) VALUES ('KSAN', 'San Diego International', 32.73, -117.19,"
                       " 17, 'US', 'America/Los_Angeles', 9401)"));
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 9, &error)) << error;
    EXPECT_EQ(d.userVersion(), 9);
    db::Statement q(d, "SELECT city FROM airport WHERE icao_code = 'KSAN'");
    ASSERT_TRUE(q.next()) << q.error();
    EXPECT_EQ(q.text(0), "");
}

namespace {

// A schema-9 airline with a row in every table a real one fills (Review Focus 2): two airplanes, one returned for
// not being paid, with cabins, holds and limits; the opening cash and a lease charge; a planned flight with its cabins
// and SimBrief plan; two settled flights with cabins, plan, phases, a service, parking, money lines and a debrief
// (check values and skips, landing, review and its items).
db::Database filledAt9() {
    db::Database d = db::Database::openInMemory();
    std::string error;
    EXPECT_TRUE(migrateAirlineDatabaseTo(d, 9, &error)) << error;
    addFlightParents(d);
    EXPECT_TRUE(d.exec(
        "INSERT INTO airport_import (imported_at, airport_count) VALUES ('2026-11-22T10:00:00Z', 2);"
        "UPDATE airplane SET free_flight_number = '8', awaiting_delivery = 0 WHERE airplane_id = 1;"
        "INSERT INTO airplane (airplane_id, registration, tail_number, aircraft_type_id, fleet_id, airframe_name,"
        "  simbrief_airframe_id, leased_on, monthly_lease_cents, location_airport_id, fuel_on_board_lb,"
        "  awaiting_delivery, returned_on, return_reason) VALUES (2, 'N815SX', 'SX', 1, 1, 'BBJ2 two', '730097_2',"
        "  '2026-11-22', 90000000, 2, 5000, 0, '2026-11-25', 'unpaid');"
        "INSERT INTO airplane_cabin (airplane_id, cabin_class, seats) VALUES (1, 'economy', 48), (2, 'economy', 48);"
        "INSERT INTO airplane_hold (airplane_id, hold, max_lb, ratio) VALUES (1, 'forward', 5000, 4),"
        "  (1, 'aft', 6000, 6);"
        "INSERT INTO airplane_limits (airplane_id, min_runway_ft, mlw_lb, passenger_weight_lb, bag_weight_lb,"
        "  max_payload_lb) VALUES (1, 6000, 146300, 190, 40, 30000), (2, 6000, 146300, 190, 40, 30000);"
        "INSERT INTO ledger_line (ledger_line_id, category, posted_at, amount_cents) VALUES"
        "  (1, 'opening_cash', '2026-11-22T10:00:00Z', 2000000000), (2, 'lease', '2026-11-22T10:00:00Z', -90000000),"
        "  (3, 'vip_fares', '2026-11-23T13:20:41Z', 2815000), (4, 'fuel', '2026-11-23T13:20:41Z', -246000);"
        "INSERT INTO lease_charge (ledger_line_id, airplane_id, period_start) VALUES (2, 1, '2026-11-22');"
        "INSERT INTO planned_flight (planned_flight_id, airplane_id, origin_airport_id, destination_airport_id,"
        "  flight_number, kind, cargo_lb, fuel_price_cents_per_100lb, planned_at, origin_runway)"
        "  VALUES (1, 1, 2, 1, '9', 'vip', 0, 4100, '2026-11-24T10:00:00Z', '27');"
        "INSERT INTO planned_flight_cabin (planned_flight_id, cabin_class, passengers) VALUES (1, 'economy', 40);"
        "INSERT INTO simbrief_plan (planned_flight_id, request_id, generated_at, imported_at, route, origin_runway,"
        "  destination_runway, cruise_altitude_ft, est_block_s, ramp_fuel_lb, enroute_burn_lb, est_landing_weight_lb,"
        "  origin_transition_altitude_ft, destination_transition_level_ft, ofp_json) VALUES (1, 'r1',"
        "  '2026-11-24T09:50:00Z', '2026-11-24T09:55:00Z', 'DCT', '27', '14R', 37000, 9000, 20000, 15000, 120000,"
        "  18000, 18000, '{}');",
        &error))
        << error;
    EXPECT_TRUE(insertFlight(d, "first", "vip", "2026-11-23T10:30:05Z", "2026-11-23T13:20:41Z", 20000));
    EXPECT_TRUE(insertFlight(d, "second", "delivery", "2026-11-23T15:00:00Z", "2026-11-23T17:00:00Z", 15000));
    EXPECT_TRUE(d.exec(
        "UPDATE flight SET origin_parking = 'Gate D14', arrival_parking = 'Parking 70' WHERE flight_id = 1;"
        "INSERT INTO flight_cabin (flight_id, cabin_class, passengers) VALUES (1, 'economy', 46);"
        "INSERT INTO flight_plan (flight_id, request_id, generated_at, imported_at, route, origin_runway,"
        "  destination_runway, cruise_altitude_ft, est_block_s, ramp_fuel_lb, enroute_burn_lb, est_landing_weight_lb,"
        "  origin_transition_altitude_ft, destination_transition_level_ft, ofp_json) VALUES (1, 'r0',"
        "  '2026-11-23T09:50:00Z', '2026-11-23T09:55:00Z', 'DCT', '14R', '27', 37000, 9000, 20000, 15000, 120000,"
        "  18000, 18000, '{}');"
        "INSERT INTO flight_money_line (ledger_line_id, flight_id) VALUES (3, 1), (4, 1);"
        "INSERT INTO flight_phase (flight_id, seq, phase, started_at) VALUES (1, 0, 'pushback', '2026-11-23T10:30:05Z'),"
        "  (1, 1, 'taxi_out', '2026-11-23T10:33:00Z');"
        "INSERT INTO flight_service (flight_id, service, started_at, ended_at) VALUES"
        "  (1, 'boarding', '2026-11-23T10:00:00Z', '2026-11-23T10:20:00Z');"
        "INSERT INTO flight_debrief (flight_id, family) VALUES (1, '737');"
        "INSERT INTO flight_check_value (flight_id, part, value) VALUES (1, 'taxi_max_kt', 25);"
        "INSERT INTO flight_check_skip (flight_id, part, reason) VALUES (1, 'std_late_s', 'no_marker');"
        "INSERT INTO flight_landing (flight_id, vs_fpm, g_hundredths, bounces, ias_kt, heading_true_deg, wind_dir_deg,"
        "  wind_kt) VALUES (1, 591, 147, 0, 125, 286, 330, 9);"
        "INSERT INTO flight_review (flight_id, summary, landing, atc, model, written_at)"
        "  VALUES (1, 'Good', 'Firm', 'Clear', 'claude-opus-5-5', '2026-11-24T00:55:00Z');"
        "INSERT INTO flight_review_item (flight_id, seq, text) VALUES (1, 0, 'Beacon first'), (1, 1, 'Flare later');",
        &error))
        << error;
    return d;
}

// Every row of every table, as text, by table name. Lookup tables a migration adds have no rows to compare before.
std::map<std::string, std::vector<std::string>> snapshot(db::Database& d) {
    std::map<std::string, std::vector<std::string>> out;
    std::vector<std::string> tables;
    {
        db::Statement names(d, "SELECT name FROM sqlite_schema WHERE type = 'table' AND name NOT LIKE 'sqlite_%'");
        while (names.next()) tables.push_back(names.text(0));
    }
    for (const std::string& t : tables) {
        db::Statement cols(d, "SELECT count(*) FROM pragma_table_info('" + t + "')");
        EXPECT_TRUE(cols.next()) << t;
        const int n = static_cast<int>(cols.integer(0));
        db::Statement rows(d, "SELECT * FROM " + t + " ORDER BY rowid");
        auto& lines = out[t];
        while (rows.next()) {
            std::string line;
            for (int c = 0; c < n; ++c) line += (rows.isNull(c) ? "NULL" : rows.text(c)) + "|";
            lines.push_back(line);
        }
        EXPECT_EQ(rows.error(), "") << t;
    }
    return out;
}

int foreignKeysOn(db::Database& d) {
    db::Statement q(d, "PRAGMA foreign_keys");
    EXPECT_TRUE(q.next());
    return static_cast<int>(q.integer(0));
}

// SQLite's 12-step rebuild of `table` with the same columns: a new table from the stored CREATE, the rows copied, the
// old one dropped, the new one renamed, the indexes recreated.
std::string sameShapeRebuild(db::Database& d, const std::string& table) {
    db::Statement create(d, "SELECT sql FROM sqlite_schema WHERE type = 'table' AND name = ?");
    create.bind(1, std::string_view(table));
    EXPECT_TRUE(create.next());
    std::string ddl = create.text(0);
    const std::string head = "CREATE TABLE " + table;
    ddl.replace(ddl.find(head), head.size(), head + "_new");
    std::string sql = ddl + ";\nINSERT INTO " + table + "_new SELECT * FROM " + table + ";\nDROP TABLE " + table +
                      ";\nALTER TABLE " + table + "_new RENAME TO " + table + ";\n";
    db::Statement indexes(d, "SELECT sql FROM sqlite_schema WHERE type = 'index' AND tbl_name = ? AND sql IS NOT NULL");
    indexes.bind(1, std::string_view(table));
    while (indexes.next()) sql += indexes.text(0) + ";\n";
    return sql;
}

}  // namespace

// Review 1.5: a rebuild runs with foreign keys off, so dropping a parent neither fails (RESTRICT) nor deletes its
// children (CASCADE).
TEST(AirlineDb, RebuildKeepsCascadeChildren) {
    db::Database d = filledAt9();
    const auto before = snapshot(d);
    const std::string sql = sameShapeRebuild(d, "flight");
    std::string error;
    ASSERT_TRUE(detail::applyMigration(d, {10, sql.c_str(), true}, &error)) << error;
    EXPECT_EQ(snapshot(d), before);
    EXPECT_EQ(foreignKeysOn(d), 1);
    EXPECT_EQ(d.userVersion(), 10);
}

// Review Focus 3: a rebuild that would leave rows pointing at nothing changes nothing.
TEST(AirlineDb, RebuildWithDanglingRowFails) {
    db::Database d = filledAt9();
    const auto before = snapshot(d);
    std::string sql = sameShapeRebuild(d, "airplane");
    const std::string copy = "INSERT INTO airplane_new SELECT * FROM airplane;";
    sql.replace(sql.find(copy), copy.size(), "");
    std::string error;
    EXPECT_FALSE(detail::applyMigration(d, {10, sql.c_str(), true}, &error));
    EXPECT_NE(error.find("foreign key check"), std::string::npos) << error;
    EXPECT_EQ(d.userVersion(), 9);
    EXPECT_EQ(snapshot(d), before);
    EXPECT_EQ(foreignKeysOn(d), 1);
}

TEST(AirlineDb, FailedRebuildTurnsForeignKeysBackOn) {
    db::Database d = filledAt9();
    std::string error;
    EXPECT_FALSE(detail::applyMigration(d, {10, "DROP TABLE flight_review_item; CREATE TABLE oops (", true}, &error));
    EXPECT_EQ(d.userVersion(), 9);
    EXPECT_TRUE(hasTable(d, "flight_review_item"));
    EXPECT_EQ(foreignKeysOn(d), 1);
}

// A plain migration still runs with foreign keys on: deleting a parent with RESTRICT children fails.
TEST(AirlineDb, PlainMigrationKeepsForeignKeysOn) {
    db::Database d = filledAt9();
    std::string error;
    EXPECT_FALSE(detail::applyMigration(d, {10, "DELETE FROM airplane WHERE airplane_id = 1", false}, &error));
    EXPECT_EQ(d.userVersion(), 9);
    EXPECT_EQ(foreignKeysOn(d), 1);
}

// Migration 10 (review 2.1): every row of a real airline survives the rebuild of airplane, planned_flight and flight,
// cascading children included (Review Focus 2).
TEST(AirlineDb, Migration10KeepsEveryRow) {
    db::Database d = filledAt9();
    auto before = snapshot(d);
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 10, &error)) << error;
    EXPECT_EQ(d.userVersion(), 10);
    auto after = snapshot(d);
    EXPECT_EQ(after["flight_kind"], (std::vector<std::string>{"passenger|", "vip|", "charter|", "cargo|", "delivery|"}));
    EXPECT_EQ(after["return_reason"], (std::vector<std::string>{"unpaid|"}));
    after.erase("flight_kind");
    after.erase("return_reason");
    EXPECT_EQ(after, before);
    db::Statement fk(d, "PRAGMA foreign_key_check");
    EXPECT_FALSE(fk.next());
    db::Statement integrity(d, "PRAGMA integrity_check");
    ASSERT_TRUE(integrity.next());
    EXPECT_EQ(integrity.text(0), "ok");
    EXPECT_EQ(foreignKeysOn(d), 1);
}

// The kinds and return reasons are lookups now: a new one is a row, not a rebuild.
TEST(AirlineDb, Migration10Lookups) {
    db::Database d = filledAt9();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabase(d, &error)) << error;
    EXPECT_FALSE(insertFlight(d, "third", "positioning", "2026-11-24T10:00:00Z", "2026-11-24T11:00:00Z", 9000));
    EXPECT_FALSE(d.exec("UPDATE planned_flight SET kind = 'positioning'"));
    ASSERT_TRUE(d.exec("INSERT INTO flight_kind (code) VALUES ('positioning')"));
    EXPECT_TRUE(insertFlight(d, "third", "positioning", "2026-11-24T10:00:00Z", "2026-11-24T11:00:00Z", 9000));
    EXPECT_TRUE(d.exec("UPDATE planned_flight SET kind = 'positioning'"));
    EXPECT_FALSE(d.exec("UPDATE airplane SET return_reason = 'sold' WHERE airplane_id = 2"));
    ASSERT_TRUE(d.exec("INSERT INTO return_reason (code) VALUES ('sold')"));
    EXPECT_TRUE(d.exec("UPDATE airplane SET return_reason = 'sold' WHERE airplane_id = 2"));
    // The rules that stay: a return needs both columns, and only passenger and cargo flights carry cargo.
    EXPECT_FALSE(d.exec("UPDATE airplane SET return_reason = NULL WHERE airplane_id = 2"));
    EXPECT_FALSE(d.exec("UPDATE planned_flight SET kind = 'vip', cargo_lb = 100"));
    EXPECT_FALSE(d.exec("DELETE FROM flight_kind WHERE code = 'vip'"));  // flights use it
}

namespace {

// The airplane rows without fleet_id, which migration 11 drops.
std::vector<std::string> airplaneRows(db::Database& d) {
    std::vector<std::string> out;
    db::Statement q(d,
                    "SELECT airplane_id, registration, COALESCE(tail_number, 'NULL'), aircraft_type_id, airframe_name,"
                    " simbrief_airframe_id, leased_on, monthly_lease_cents, location_airport_id, fuel_on_board_lb,"
                    " awaiting_delivery, COALESCE(returned_on, 'NULL'), COALESCE(return_reason, 'NULL'),"
                    " COALESCE(free_flight_number, 'NULL') FROM airplane ORDER BY airplane_id");
    while (q.next()) {
        std::string line;
        for (int c = 0; c < 14; ++c) line += q.text(c) + "|";
        out.push_back(line);
    }
    return out;
}

}  // namespace

TEST(AirlineDb, Migration11FromEmpty) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 11, &error)) << error;
    EXPECT_FALSE(hasTable(d, "fleet"));
    for (const char* t : {"airplane_simbrief", "instant_delivery", "instant_delivery_line", "lease_refund"}) {
        EXPECT_TRUE(hasTable(d, t)) << t;
    }
    db::Statement fk(d, "PRAGMA foreign_key_check");
    EXPECT_FALSE(fk.next());
    const std::string plan =
        queryPlan(d, "SELECT airplane_id FROM airplane WHERE registration = 'N814SX' AND returned_on IS NULL");
    EXPECT_NE(plan.find("airplane_registration_in_fleet"), std::string::npos) << plan;
    db::Statement reasons(d, "SELECT group_concat(code, ',') FROM (SELECT code FROM return_reason ORDER BY code)");
    ASSERT_TRUE(reasons.next());
    EXPECT_EQ(reasons.text(0), "returned,unpaid");
    db::Statement categories(d, "SELECT COUNT(*) FROM ledger_category WHERE code IN ('delivery_fee', 'lease_refund')");
    ASSERT_TRUE(categories.next());
    EXPECT_EQ(categories.integer(0), 2);
}

// Migration 11 keeps every airplane, its children and its charges; only the fleet goes.
TEST(AirlineDb, Migration11KeepsAirplanes) {
    db::Database d = filledAt9();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 10, &error)) << error;
    const auto airplanesBefore = airplaneRows(d);
    auto before = snapshot(d);
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 11, &error)) << error;
    EXPECT_EQ(d.userVersion(), 11);
    EXPECT_EQ(airplaneRows(d), airplanesBefore);
    auto after = snapshot(d);
    for (const char* t : {"fleet", "airplane", "return_reason", "ledger_category"}) before.erase(t);
    for (const char* t : {"airplane", "return_reason", "ledger_category", "airplane_simbrief", "instant_delivery",
                          "instant_delivery_line", "lease_refund"}) {
        after.erase(t);
    }
    EXPECT_EQ(after, before);
    db::Statement simbrief(d, "SELECT COUNT(*) FROM airplane_simbrief");
    ASSERT_TRUE(simbrief.next());
    EXPECT_EQ(simbrief.integer(0), 0);
    db::Statement fk(d, "PRAGMA foreign_key_check");
    EXPECT_FALSE(fk.next());
    db::Statement integrity(d, "PRAGMA integrity_check");
    ASSERT_TRUE(integrity.next());
    EXPECT_EQ(integrity.text(0), "ok");
}

// D-246: the flight number is unique among ships in the fleet only.
TEST(AirlineDb, FlightNumberReusableAfterReturn) {
    db::Database d = migrated();
    addParents(d);
    ASSERT_TRUE(d.exec("UPDATE airplane SET free_flight_number = '8' WHERE airplane_id = 1"));
    const std::string second =
        "INSERT INTO airplane (airplane_id, layout_id, leased_on, hourly_lease_cents, location_airport_id,"
        " fuel_on_board_lb, awaiting_delivery, free_flight_number) VALUES (2, 1, '2026-12-01', 60000, 1, 0, 1, '8')";
    EXPECT_FALSE(d.exec(second));  // both in the fleet
    ASSERT_TRUE(d.exec("UPDATE airplane SET returned_on = '2026-11-30', return_reason = 'returned' WHERE airplane_id = 1"));
    EXPECT_TRUE(d.exec(second));
}

TEST(AirlineDb, Migration12KeepsEveryRow) {
    db::Database d = filledAt9();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 11, &error)) << error;
    auto before = snapshot(d);
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 12, &error)) << error;
    EXPECT_EQ(d.userVersion(), 12);
    auto after = snapshot(d);
    for (const char* t : {"accepted_breakdown", "accepted_line", "accepted_line_quantity",
                          "planned_flight_acceptance", "flight_acceptance"}) {
        ASSERT_TRUE(after.contains(t)) << t;
        EXPECT_TRUE(after[t].empty()) << t;
        after.erase(t);
    }
    // planned_flight and flight gain additional_fuel_lb = 0 at the end of each row.
    for (const char* t : {"planned_flight", "flight"}) {
        ASSERT_EQ(after[t].size(), before[t].size()) << t;
        for (std::size_t i = 0; i < after[t].size(); ++i) EXPECT_EQ(after[t][i], before[t][i] + "0|") << t;
        after.erase(t);
        before.erase(t);
    }
    EXPECT_EQ(after, before);
    db::Statement fk(d, "PRAGMA foreign_key_check");
    EXPECT_FALSE(fk.next());
}

// D-254: the destination altimeter in seconds late is a new part; the old one stays for the flights that have it.
TEST(AirlineDb, Migration13AddsDestinationBaroLate) {
    db::Database d = filledAt9();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 12, &error)) << error;
    auto before = snapshot(d);
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 13, &error)) << error;
    EXPECT_EQ(d.userVersion(), 13);
    db::Statement q(d, "SELECT COUNT(*) FROM check_part WHERE code IN ('destination_baro_late_s',"
                       " 'destination_baro_off_tenths')");
    ASSERT_TRUE(q.next());
    EXPECT_EQ(q.integer(0), 2);
    auto after = snapshot(d);
    ASSERT_TRUE(after.contains("check_part"));
    EXPECT_EQ(after["check_part"].size(), before["check_part"].size() + 1);
    after.erase("check_part");
    before.erase("check_part");
    EXPECT_EQ(after, before);
}

// D-262: the landing's runway and where the wheels touched; rows written before keep '' and NULL.
TEST(AirlineDb, Migration14AddsLandingColumns) {
    db::Database d = filledAt9();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 13, &error)) << error;
    auto before = snapshot(d);
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 14, &error)) << error;
    EXPECT_EQ(d.userVersion(), 14);
    db::Statement q(d, "SELECT runway, past_threshold_m IS NULL, touchdown_off_centreline_dm IS NULL FROM flight_landing");
    ASSERT_TRUE(q.next()) << "filledAt9 has a landing";
    EXPECT_EQ(q.text(0), "");
    EXPECT_EQ(q.integer(1), 1);
    EXPECT_EQ(q.integer(2), 1);
    auto after = snapshot(d);
    ASSERT_EQ(after["flight_landing"].size(), before["flight_landing"].size());
    after.erase("flight_landing");
    before.erase("flight_landing");
    EXPECT_EQ(after, before);
    EXPECT_FALSE(d.exec("UPDATE flight_landing SET past_threshold_m = 20000"));  // the CHECK
}

// Fix step 4 (D-300, D-301): settled flights' tracks, one row per flight and its thinned points. Nothing else changes.
TEST(AirlineDb, Migration17AddsTracks) {
    db::Database d = filledAt9();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 16, &error)) << error;
    const auto before = snapshot(d);
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 17, &error)) << error;
    EXPECT_EQ(d.userVersion(), 17);
    auto after = snapshot(d);
    EXPECT_TRUE(after["flight_track"].empty());
    EXPECT_TRUE(after["flight_track_point"].empty());
    after.erase("flight_track");
    after.erase("flight_track_point");
    EXPECT_EQ(after, before);

    db::Statement q(d, "SELECT flight_id FROM flight LIMIT 1");
    ASSERT_TRUE(q.next()) << "filledAt9 has a flight";
    const std::string id = std::to_string(q.integer(0));
    EXPECT_FALSE(d.exec("INSERT INTO flight_track_point VALUES (" + id + ", 0, 47.5, -122.3, 0)"))
        << "a point needs its flight_track row";
    ASSERT_TRUE(d.exec("INSERT INTO flight_track VALUES (" + id + ", 1000, 35000)"));
    ASSERT_TRUE(d.exec("INSERT INTO flight_track_point VALUES (" + id + ", 0, 47.5, -122.3, 0)"));
    EXPECT_FALSE(d.exec("INSERT INTO flight_track_point VALUES (" + id + ", 1, 91, -122.3, 0)"));  // the CHECK
    ASSERT_TRUE(d.exec("DELETE FROM flight_track WHERE flight_id = " + id));
    db::Statement left(d, "SELECT COUNT(*) FROM flight_track_point");
    ASSERT_TRUE(left.next());
    EXPECT_EQ(left.integer(0), 0) << "points go with their track";
}

// Milestone 18 (D-284, D-288): airplane gets each type's frozen lease per block hour, returned airplanes included; the
// monthly lease's tables and the ledger's opening cash, delivery fee and refund categories go.
TEST(AirlineDb, MigrationSixteenAirplaneHourlyLease) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 15, &error)) << error;
    ASSERT_TRUE(d.exec(
        "INSERT INTO airport (airport_id, icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
        "  longest_runway_ft) VALUES (1, 'KBFI', 'Boeing Field', 47.53, -122.30, 21, 'US', 'America/Los_Angeles', 10007);"
        "INSERT INTO aircraft_type (aircraft_type_id, code, family, role, turnaround_min, cruise_speed_kt) VALUES"
        "  (1, '737-800', '737', 'airliner', 35, 450), (2, '777-300ER', '777', 'airliner', 60, 490);"
        "INSERT INTO airplane (airplane_id, registration, aircraft_type_id, airframe_name, simbrief_airframe_id,"
        "  leased_on, monthly_lease_cents, location_airport_id, fuel_on_board_lb, awaiting_delivery, returned_on,"
        "  return_reason) VALUES"
        "  (1, 'N1', 1, '737-800 Two-class', 'a1', '2026-11-22', 23500000, 1, 0, 0, NULL, NULL),"
        "  (2, 'N3', 2, '777-300ER Standard', 'a3', '2026-11-22', 38500000, 1, 0, 0, '2026-11-25', 'returned');"
        "INSERT INTO ledger_line (ledger_line_id, category, posted_at, amount_cents) VALUES"
        "  (1, 'opening_cash', '2026-11-22T00:00:00Z', 500000000), (2, 'lease', '2026-11-22T00:00:00Z', -23500000);"
        "INSERT INTO lease_charge (ledger_line_id, airplane_id, period_start) VALUES (2, 1, '2026-11-22');"));
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 16, &error)) << error;
    EXPECT_EQ(d.userVersion(), 16);
    db::Statement lease(d, "SELECT group_concat(hourly_lease_cents, ',') FROM"
                           " (SELECT hourly_lease_cents FROM airplane ORDER BY airplane_id)");
    ASSERT_TRUE(lease.next());
    EXPECT_EQ(lease.text(0), "94000,400000");
    for (const char* t : {"lease_charge", "lease_refund", "instant_delivery_line"}) EXPECT_FALSE(hasTable(d, t)) << t;
    db::Statement categories(d, "SELECT group_concat(code, ',') FROM (SELECT code FROM ledger_category"
                                " WHERE code IN ('self_delivery_bonus', 'opening_cash', 'delivery_fee', 'lease_refund'))");
    ASSERT_TRUE(categories.next());
    EXPECT_EQ(categories.text(0), "self_delivery_bonus");
    db::Statement lines(d, "SELECT count(*) FROM ledger_line");
    ASSERT_TRUE(lines.next());
    EXPECT_EQ(lines.integer(0), 0);
    db::Statement fk(d, "PRAGMA foreign_key_check");
    EXPECT_FALSE(fk.next());
    EXPECT_FALSE(d.exec("UPDATE airplane SET hourly_lease_cents = 94001"));  // the CHECK
}

// D-294: a migration's C++ step runs inside its transaction, after its SQL; if it fails, nothing is kept.
TEST(AirlineDb, MigrationStepRunsInTransaction) {
    db::Database d = db::Database::openInMemory();
    std::string error;
    const detail::Migration good{1, "CREATE TABLE t (x INTEGER) STRICT;", false,
                                 [](db::Database& db, std::string*) { return db.exec("INSERT INTO t VALUES (1)"); }};
    ASSERT_TRUE(detail::applyMigration(d, good, &error)) << error;
    EXPECT_EQ(d.userVersion(), 1);
    db::Statement rows(d, "SELECT count(*) FROM t");
    ASSERT_TRUE(rows.next());
    EXPECT_EQ(rows.integer(0), 1);

    const detail::Migration bad{2, "CREATE TABLE u (x INTEGER) STRICT;", true, [](db::Database& db, std::string* why) {
                                    db.exec("INSERT INTO t VALUES (2)");
                                    if (why) *why = "the step said no";
                                    return false;
                                }};
    EXPECT_FALSE(detail::applyMigration(d, bad, &error));
    EXPECT_NE(error.find("the step said no"), std::string::npos) << error;
    EXPECT_EQ(d.userVersion(), 1);
    EXPECT_FALSE(hasTable(d, "u"));
    db::Statement again(d, "SELECT count(*) FROM t");
    ASSERT_TRUE(again.next());
    EXPECT_EQ(again.integer(0), 1);
}

// D-282: the handling line is "Ground crew" everywhere, like the board's GRD CREW. Only the lookup's label changes.
TEST(AirlineDb, Migration15RenamesHandling) {
    db::Database d = filledAt9();
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 14, &error)) << error;
    auto before = snapshot(d);
    ASSERT_TRUE(migrateAirlineDatabaseTo(d, 15, &error)) << error;
    EXPECT_EQ(d.userVersion(), 15);
    db::Statement q(d, "SELECT label FROM ledger_category WHERE code = 'handling'");
    ASSERT_TRUE(q.next());
    EXPECT_EQ(q.text(0), "Ground crew");
    auto after = snapshot(d);
    ASSERT_EQ(after["ledger_category"].size(), before["ledger_category"].size());
    after.erase("ledger_category");
    before.erase("ledger_category");
    EXPECT_EQ(after, before);
}

// Milestone 19a (D-307, D-309): journeys, their legs, the skipped digits and the links to flights and planned flights.
namespace {

void addJourney(db::Database& d) {
    addFlightParents(d);
    ASSERT_TRUE(d.exec(
        "INSERT INTO journey (journey_id, name, layout_id, start_airport_id, airplane_id, first_flight_number,"
        "  created_at) VALUES (1, 'Around the World', 1, 1, 1, 1200, '2026-12-01T10:00:00Z');"
        "INSERT INTO journey_skipped_digit VALUES (1, 3), (1, 9);"
        "INSERT INTO journey_leg (journey_leg_id, journey_id, seq, destination_airport_id, connecting, flight_number)"
        "  VALUES (1, 1, 1, 2, 0, '1201'), (2, 1, 2, 1, 1, '1204');"));
}

}  // namespace

TEST(AirlineDb, Migration19CreatesJourneyTables) {
    db::Database d = migrated();
    EXPECT_GE(d.userVersion(), 19);
    for (const char* table :
         {"journey", "journey_skipped_digit", "journey_leg", "journey_leg_flight", "planned_flight_journey_leg"}) {
        EXPECT_TRUE(hasTable(d, table)) << table;
        db::Statement strict(d, "SELECT strict FROM pragma_table_list WHERE name = ?");
        strict.bind(1, std::string_view(table));
        ASSERT_TRUE(strict.next()) << table;
        EXPECT_EQ(strict.integer(0), 1) << table;
    }
    addJourney(d);
    db::Statement fk(d, "PRAGMA foreign_key_check");
    EXPECT_FALSE(fk.next());
}

TEST(AirlineDb, JourneyLegRules) {
    db::Database d = migrated();
    addJourney(d);
    const auto leg = [&](int seq, int connecting, const std::string& number) {
        return d.exec("INSERT INTO journey_leg (journey_id, seq, destination_airport_id, connecting, flight_number)"
                      " VALUES (1, " + std::to_string(seq) + ", 2, " + std::to_string(connecting) + ", '" + number +
                      "')");
    };
    EXPECT_FALSE(d.exec("DELETE FROM journey_leg WHERE seq = 1") && leg(1, 1, "1301")) << "leg 1 connecting";
    ASSERT_TRUE(leg(1, 0, "1201"));
    EXPECT_FALSE(leg(3, 0, "099"));
    EXPECT_FALSE(leg(3, 0, "12A"));
    EXPECT_FALSE(leg(3, 0, "12345"));
    EXPECT_FALSE(leg(3, 0, "99"));
    EXPECT_FALSE(leg(3, 0, "1201")) << "a number another leg has";
    EXPECT_FALSE(leg(2, 0, "1301")) << "the same seq twice";
    EXPECT_TRUE(leg(3, 0, "1301"));
    EXPECT_FALSE(d.exec("INSERT INTO journey_skipped_digit VALUES (1, 10)"));
    EXPECT_FALSE(d.exec("INSERT INTO journey (name, layout_id, start_airport_id, first_flight_number, created_at)"
                        " VALUES ('Short', 1, 1, 99, '2026-12-01T10:00:00Z')"));
    EXPECT_FALSE(d.exec("INSERT INTO journey (name, layout_id, start_airport_id, airplane_id, first_flight_number,"
                        " created_at) VALUES ('Second', 1, 1, 1, 2000, '2026-12-01T10:00:00Z')"))
        << "one journey per ship";
}

TEST(AirlineDb, FlownLegKeepsItsFlight) {
    db::Database d = migrated();
    addJourney(d);
    ASSERT_TRUE(insertFlight(d, "2026-11-23T10:30:05.120Z", "passenger", "2026-11-23T10:30:05Z",
                             "2026-11-23T13:20:41Z", 20000));
    ASSERT_TRUE(d.exec("INSERT INTO journey_leg_flight VALUES (1, 1)"));
    EXPECT_FALSE(d.exec("INSERT INTO journey_leg_flight VALUES (2, 1)")) << "one leg per flight";
    EXPECT_FALSE(d.exec("DELETE FROM flight WHERE flight_id = 1")) << "a linked flight can't go";
    ASSERT_TRUE(d.exec("DELETE FROM journey WHERE journey_id = 1"));
    db::Statement q(d, "SELECT (SELECT COUNT(*) FROM flight), (SELECT COUNT(*) FROM journey_leg_flight),"
                       " (SELECT COUNT(*) FROM journey_leg), (SELECT COUNT(*) FROM journey_skipped_digit)");
    ASSERT_TRUE(q.next());
    EXPECT_EQ(q.integer(0), 1);
    EXPECT_EQ(q.integer(1), 0);
    EXPECT_EQ(q.integer(2), 0);
    EXPECT_EQ(q.integer(3), 0);
}

TEST(AirlineDb, PlannedLegBlocksDelete) {
    db::Database d = migrated();
    addJourney(d);
    ASSERT_TRUE(d.exec("INSERT INTO planned_flight (planned_flight_id, airplane_id, origin_airport_id,"
                       " destination_airport_id, flight_number, kind, cargo_lb, fuel_price_cents_per_100lb, planned_at)"
                       " VALUES (1, 1, 1, 2, '1201', 'vip', 0, 4100, '2026-11-23T14:00:00Z');"
                       "INSERT INTO planned_flight_journey_leg VALUES (1, 1)"));
    EXPECT_FALSE(d.exec("DELETE FROM journey WHERE journey_id = 1"));
    ASSERT_TRUE(d.exec("DELETE FROM planned_flight WHERE planned_flight_id = 1"));
    db::Statement q(d, "SELECT COUNT(*) FROM planned_flight_journey_leg");
    ASSERT_TRUE(q.next());
    EXPECT_EQ(q.integer(0), 0) << "the link goes with its planned flight";
    EXPECT_TRUE(d.exec("DELETE FROM journey WHERE journey_id = 1"));
}

TEST(AirlineDb, JourneyQueriesUseIndexes) {
    db::Database d = migrated();
    for (const std::string sql : {
             "SELECT journey_leg_id FROM journey_leg WHERE journey_id = 1 ORDER BY seq",
             "SELECT journey_leg_id FROM journey_leg_flight WHERE flight_id = 1",
             "SELECT journey_id FROM journey WHERE airplane_id = 1",
             "SELECT journey_leg_id FROM planned_flight_journey_leg WHERE planned_flight_id = 1",
             "SELECT journey_id FROM journey WHERE layout_id = 1",
             "SELECT journey_leg_id FROM journey_leg WHERE destination_airport_id = 1",
             "SELECT journey_leg_id FROM journey_leg WHERE flight_number = '1201'",
         }) {
        const std::string plan = queryPlan(d, sql);
        EXPECT_EQ(plan.find("SCAN"), std::string::npos) << sql << "\n" << plan;
        EXPECT_EQ(plan.find("TEMP B-TREE"), std::string::npos) << sql << "\n" << plan;
    }
}

// Milestone 21 (D-328, D-338): rotations. A departed leg can't be deleted.
TEST(AirlineDb, Migration20) {
    db::Database d = migrated();
    EXPECT_EQ(d.userVersion(), 20);
    for (const char* table : {"rotation_ship", "ship_day", "scheduled_leg", "scheduled_leg_cabin", "background_leg",
                              "background_leg_phase", "background_leg_settlement", "background_leg_money_line"}) {
        EXPECT_TRUE(hasTable(d, table)) << table;
        db::Statement strict(d, "SELECT strict FROM pragma_table_list WHERE name = ?");
        strict.bind(1, std::string_view(table));
        ASSERT_TRUE(strict.next()) << table;
        EXPECT_EQ(strict.integer(0), 1) << table;
    }
    db::Statement cat(d, "SELECT label FROM ledger_category WHERE code = 'admin_fees'");
    ASSERT_TRUE(cat.next());
    EXPECT_EQ(cat.text(0), "Admin fees");
    addJourney(d);
    ASSERT_TRUE(d.exec("UPDATE journey SET airplane_id = NULL"));
    std::string error;
    ASSERT_TRUE(d.exec(
        "INSERT INTO rotation_ship (airplane_id, journey_id, paused, removing, active_since)"
        "  VALUES (1, 1, 0, 0, '2026-12-04T10:00:00Z');"
        "INSERT INTO ship_day (ship_day_id, airplane_id, journey_id, dispatched_at)"
        "  VALUES (1, 1, 1, '2026-12-04T12:30:00Z');"
        "INSERT INTO scheduled_leg (scheduled_leg_id, ship_day_id, journey_leg_id, day_seq, scheduled_out_at,"
        "  scheduled_in_at, cargo_lb) VALUES (1, 1, 1, 1, '2026-12-04T12:30:00Z', '2026-12-04T14:15:00Z', 0),"
        "  (2, 1, 2, 2, '2026-12-04T15:35:00Z', '2026-12-04T17:20:00Z', 0);"
        "INSERT INTO scheduled_leg_cabin VALUES (1, 'economy', 140);"
        "INSERT INTO background_leg (scheduled_leg_id, block_out_at, takeoff_at, landing_at, block_in_at,"
        "  fuel_on_record_lb, fuel_out_lb, fuel_in_lb) VALUES (1, '2026-12-04T12:30:00Z', '2026-12-04T12:36:00Z',"
        "  '2026-12-04T14:11:00Z', '2026-12-04T14:15:00Z', 4000, 18000, 9000);"
        "INSERT INTO background_leg_phase VALUES (1, 0, 'pushback', '2026-12-04T12:30:00Z');",
        &error)) << error;
    db::Statement fk(d, "PRAGMA foreign_key_check");
    EXPECT_FALSE(fk.next());
    EXPECT_FALSE(d.exec("DELETE FROM scheduled_leg WHERE scheduled_leg_id = 1")) << "a departed leg (RESTRICT)";
    EXPECT_TRUE(d.exec("DELETE FROM scheduled_leg WHERE scheduled_leg_id = 2")) << "an undeparted leg";
    EXPECT_FALSE(d.exec("UPDATE rotation_ship SET paused = 1, removing = 1")) << "paused and removing at once";
    EXPECT_FALSE(d.exec("INSERT INTO background_leg (scheduled_leg_id, block_out_at, takeoff_at, landing_at,"
                        " block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb) VALUES (2, '2026-12-04T15:35:00Z',"
                        " '2026-12-04T15:30:00Z', '2026-12-04T17:00:00Z', '2026-12-04T17:20:00Z', 0, 0, 0)"))
        << "takeoff before block out";
}
