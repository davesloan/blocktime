// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The pilot logbook (D-293, D-299): flights, hours and average block by family and in total, and the longest flight.

#include "logbook.h"

#include <string>

#include <gtest/gtest.h>

#include "airline_queries.h"
#include "test_airline.h"

using namespace blocktime;

namespace {

// Airport ids in the test airline: KBFI 1, KSAN 2, KSHT 3.
constexpr int kKbfi = 1, kKsan = 2, kKsht = 3;

// The test airline (N814SX, N738BT: 737s) plus a 777-300ER, N916SX.
db::Database airlineWith777() {
    db::Database db = test::testAirline();
    EXPECT_TRUE(db.exec(
        "INSERT INTO airport (icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
        " longest_runway_ft) VALUES ('KPAE', 'Paine Field', 47.9063, -122.2815, 606, 'US', 'America/Los_Angeles',"
        " 9010)"));
    const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    const LeaseRequest req{test::test77wReading(), catalog.type("777-300ER"), catalog.airframe("777-300ER Standard"),
                           "916", std::nullopt, test::testAirlineConfig().foundedOn};
    EXPECT_EQ(leaseAirplane(db, req, Rates{}, 3).refusal, "");
    return db;
}

// A settled flight on `registration`, `seconds` long, blocking out at `out` (an ISO instant), parked at `arrival`.
void insertFlight(db::Database& db, const std::string& logId, const std::string& registration, int origin,
                  int planned, int arrival, const std::string& out, int seconds) {
    std::string error;
    ASSERT_TRUE(db.exec(
        "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
        " planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at,"
        " block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb)"
        " SELECT '" + logId + "', airplane_id, '1', 'vip', " + std::to_string(origin) + ", " +
        std::to_string(planned) + ", " + std::to_string(arrival) + ", 0, 4100, '2026-11-23T00:00:00Z', '" + out +
        "', strftime('%Y-%m-%dT%H:%M:%SZ', unixepoch('" + out + "') + " + std::to_string(seconds) +
        ", 'unixepoch'), 0, 20000, 5000 FROM airplane WHERE registration = '" + registration + "'",
                        &error))
        << error;
}

void expectRow(const LogbookRow& row, const std::string& family, int flights, std::int64_t seconds) {
    EXPECT_EQ(row.family, family);
    EXPECT_EQ(row.flights, flights);
    EXPECT_EQ(row.blockSeconds, seconds);
}

}  // namespace

TEST(Logbook, EmptyAirline) {
    db::Database db = test::testAirline();
    const auto book = readLogbook(db);
    ASSERT_TRUE(book);
    ASSERT_EQ(book->families.size(), 2u);
    expectRow(book->families[0], "737", 0, 0);
    expectRow(book->families[1], "777", 0, 0);
    EXPECT_EQ(book->total.flights, 0);
    EXPECT_FALSE(book->longest);
    EXPECT_EQ(logbookAverage(book->total), "—");
    EXPECT_EQ(logbookHours(0), "0.0");

    const Logbook empty = emptyLogbook();
    ASSERT_EQ(empty.families.size(), 2u);
    expectRow(empty.families[0], "737", 0, 0);
    expectRow(empty.families[1], "777", 0, 0);
    EXPECT_FALSE(empty.longest);
}

TEST(Logbook, ByFamily) {
    db::Database db = airlineWith777();
    insertFlight(db, "a", "N738BT", kKbfi, kKsan, kKsan, "2026-11-23T01:00:00Z", 4000);
    insertFlight(db, "b", "N814SX", kKsan, kKbfi, kKbfi, "2026-11-24T01:00:00Z", 5000);
    insertFlight(db, "c", "N916SX", kKbfi, kKsan, kKsan, "2026-11-25T01:00:00Z", 7143);
    const auto book = readLogbook(db);
    ASSERT_TRUE(book);
    ASSERT_EQ(book->families.size(), 2u);
    expectRow(book->families[0], "737", 2, 9000);
    expectRow(book->families[1], "777", 1, 7143);
    expectRow(book->total, "", 3, 16143);
    EXPECT_EQ(logbookAverage(book->families[0]), "1:15");
}

TEST(Logbook, OneFamily) {
    db::Database db = airlineWith777();
    insertFlight(db, "a", "N916SX", kKbfi, kKsan, kKsan, "2026-11-25T01:00:00Z", 7143);
    const auto book = readLogbook(db);
    ASSERT_TRUE(book);
    ASSERT_EQ(book->families.size(), 2u);
    expectRow(book->families[0], "737", 0, 0);
    expectRow(book->families[1], "777", 1, 7143);
    EXPECT_EQ(logbookAverage(book->families[0]), "—");
}

TEST(Logbook, ReturnedAirplaneStillCounts) {
    db::Database db = test::testAirline();
    insertFlight(db, "a", "N738BT", kKbfi, kKsan, kKsan, "2026-11-23T01:00:00Z", 4000);
    db::Statement id(db, "SELECT airplane_id FROM airplane WHERE registration = 'N738BT'");
    ASSERT_TRUE(id.next());
    ASSERT_EQ(returnAirplane(db, id.integer(0), test::testAirlineConfig().foundedOn), "");
    const auto book = readLogbook(db);
    ASSERT_TRUE(book);
    expectRow(book->families[0], "737", 1, 4000);
    EXPECT_EQ(book->total.flights, 1);
}

TEST(Logbook, TotalEqualsHoursFlown) {
    db::Database db = airlineWith777();
    insertFlight(db, "a", "N916SX", kKsan, kKbfi, kKbfi, "2026-11-23T01:00:00Z", 7143);
    insertFlight(db, "b", "N738BT", kKbfi, kKsan, kKsan, "2026-11-24T01:00:00Z", 6871);
    insertFlight(db, "c", "N814SX", kKsan, kKbfi, kKbfi, "2026-11-25T01:00:00Z", 6793);
    const auto book = readLogbook(db);
    ASSERT_TRUE(book);
    EXPECT_EQ(book->total.blockSeconds, 7143 + 6871 + 6793);
    EXPECT_DOUBLE_EQ(static_cast<double>(book->total.blockSeconds) / 3600.0, *hoursFlown(db));
}

TEST(Logbook, LongestShowsWhereItParked) {
    db::Database db = airlineWith777();
    insertFlight(db, "a", "N738BT", kKbfi, kKsan, kKsan, "2026-11-23T01:00:00Z", 4000);
    insertFlight(db, "b", "N916SX", kKbfi, kKsan, kKsht, "2026-11-24T01:00:00Z", 7143);  // diverted to KSHT
    const auto book = readLogbook(db);
    ASSERT_TRUE(book);
    ASSERT_TRUE(book->longest);
    EXPECT_EQ(book->longest->originIcao, "KBFI");
    EXPECT_EQ(book->longest->arrivalIcao, "KSHT");
    EXPECT_EQ(book->longest->typeCode, "777-300ER");
    EXPECT_EQ(book->longest->registration, "N916SX");
    EXPECT_EQ(book->longest->blockSeconds, 7143);
}

TEST(Logbook, LongestTieGoesToEarlier) {
    db::Database db = test::testAirline();
    insertFlight(db, "later", "N738BT", kKsan, kKbfi, kKbfi, "2026-11-25T01:00:00Z", 6000);
    insertFlight(db, "earlier", "N814SX", kKbfi, kKsan, kKsan, "2026-11-23T01:00:00Z", 6000);
    const auto book = readLogbook(db);
    ASSERT_TRUE(book);
    ASSERT_TRUE(book->longest);
    EXPECT_EQ(book->longest->registration, "N814SX");
    EXPECT_EQ(book->longest->originIcao, "KBFI");
}

TEST(Logbook, Formats) {
    EXPECT_EQ(logbookHours(42195), "11.7");
    EXPECT_EQ(logbookHours(66378), "18.4");
    EXPECT_EQ(logbookBlockTime(7143), "1:59");
    EXPECT_EQ(logbookBlockTime(6046), "1:41");
    EXPECT_EQ(logbookBlockTime(29), "0:00");
    EXPECT_EQ(logbookAverage({"", 13, 66378}), "1:25");
}
