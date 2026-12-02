// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A small real airline for tests (milestone 5): the repo's aircraft files, three airports and two airplanes at KBFI,
// leased through the same code the app uses. Used by blocktime-tests and blocktime-qt-tests.

#pragma once

#include <optional>
#include <string>

#include <gtest/gtest.h>

#include "airline_config.h"
#include "airline_db.h"
#include "catalog.h"
#include "fleet_rules.h"
#include "journey_store.h"
#include "layouts.h"
#include "leasing.h"
#include "rates.h"
#include "sqlite_db.h"

namespace blocktime::test {

inline AirlineConfig testAirlineConfig() {
    using namespace std::chrono;
    AirlineConfig c;
    c.identity = {"Soxxly Airlines", "XLY", "SOCKS"};
    c.foundedOn = Date{year{2026}, month{11}, day{22}};
    return c;
}

// Dave's BBJ2's SimBrief airframe (docs/notes/simbrief-airframes.md).
inline SimbriefReading testBbjReading() {
    SimbriefReading r;
    r.internalId = "730097_1790536204614";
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

// A 737-800 two-class whose SimBrief values give the old catalog's holds (7,500 / 9,500) and max payload (47,000).
inline SimbriefReading test738Reading() {
    SimbriefReading r = testBbjReading();
    r.internalId = "test_738";
    r.baseType = "B738";
    r.maxPassengers = 160;
    r.emptyWeightLb = 91300;
    r.mtowLb = 174200;
    r.maxFuelLb = 46063;
    r.maxCargoLb = 17000;
    return r;
}

// A 777-300ER (Standard layout, 370 seats, the max cargo its holds are split from). Its factory, KPAE, isn't one of
// the test airline's airports: add it before leasing.
inline SimbriefReading test77wReading() {
    SimbriefReading r = testBbjReading();
    r.internalId = "test_77w";
    r.baseType = "B77W";
    r.maxPassengers = 370;
    r.emptyWeightLb = 370000;
    r.mzfwLb = 524000;
    r.mtowLb = 775000;
    r.mlwLb = 554000;
    r.maxFuelLb = 320863;
    r.maxCargoLb = 82020;
    r.minRunwayFt = 9000;
    return r;
}

// The test airline's ships (D-304): leased in this order, so their airplane_ids.
inline constexpr std::int64_t kBbjShip = 1;  // the BBJ2
inline constexpr std::int64_t k738Ship = 2;  // the 737-800 two-class

// Migrates `db` and fills it: KBFI, KSAN and KSHT (a 5,000 ft runway), the layouts, Ship 1 (BBJ2 VIP, awaiting
// delivery, flight number 8) and Ship 2 (737-800 Premium, delivered, no flight number), both at KBFI. Leasing them
// writes both layouts' SimBrief profiles.
inline void setUpTestAirline(db::Database& db) {
    std::string error;
    ASSERT_TRUE(migrateAirlineDatabase(db, &error)) << error;
    ASSERT_TRUE(db.exec(
        "INSERT INTO airport (icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
        " longest_runway_ft) VALUES"
        " ('KBFI', 'Boeing Field', 47.53, -122.302, 21, 'US', 'America/Los_Angeles', 10007),"
        " ('KSAN', 'San Diego International', 32.7336, -117.19, 17, 'US', 'America/Los_Angeles', 9401),"
        " ('KSHT', 'Short Field', 47.0, -120.0, 1000, 'US', 'America/Los_Angeles', 5000)"));
    const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    ASSERT_EQ(catalog.types.size(), 6u);
    const AirlineConfig config = testAirlineConfig();
    ASSERT_TRUE(syncCatalogTypes(db, catalog, &error)) << error;
    ASSERT_TRUE(syncCatalogLayouts(db, catalog, &error)) << error;
    const LeaseRequest bbj{testBbjReading(), catalog.type("737-800 BBJ2"), catalog.airframe("737-800 BBJ2 VIP"), "8",
                           std::nullopt, config.foundedOn};
    ASSERT_EQ(leaseAirplane(db, bbj, Rates{}, 2).refusal, "");
    // Instant delivery to its own factory: delivered at KBFI, free.
    const LeaseRequest b738{test738Reading(), catalog.type("737-800"), catalog.airframe("737-800 Premium"), "",
                            std::string("KBFI"), config.foundedOn};
    ASSERT_EQ(leaseAirplane(db, b738, Rates{}, 2).refusal, "");
}

// Journeys (milestones 19a, 19b): the airports the journey tests fly between (KSAN is already there), with LFPG to
// OMDB for a long leg, PANC and RJTT across the antimeridian, and KXSR, a 4,000 ft strip.
inline void addJourneyAirports(db::Database& db) {
    ASSERT_TRUE(db.exec(
        "INSERT INTO airport (icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
        " longest_runway_ft) VALUES"
        " ('KBOS', 'Boston Logan', 42.3643, -71.0052, 20, 'US', 'America/New_York', 10083),"
        " ('CYYR', 'Goose Bay', 53.3192, -60.4258, 160, 'CA', 'America/Goose_Bay', 11046),"
        " ('BIKF', 'Keflavik', 63.985, -22.6056, 171, 'IS', 'Atlantic/Reykjavik', 10056),"
        " ('EIDW', 'Dublin', 53.4213, -6.2701, 242, 'IE', 'Europe/Dublin', 10200),"
        " ('KSLC', 'Salt Lake City', 40.7884, -111.9778, 4227, 'US', 'America/Denver', 12003),"
        " ('KABQ', 'Albuquerque', 35.0402, -106.6091, 5355, 'US', 'America/Denver', 13793),"
        " ('LFPG', 'Paris Charles de Gaulle', 49.0097, 2.5479, 392, 'FR', 'Europe/Paris', 13829),"
        " ('OMDB', 'Dubai', 25.2528, 55.3644, 62, 'AE', 'Asia/Dubai', 13124),"
        " ('PANC', 'Anchorage', 61.1744, -149.9964, 152, 'US', 'America/Anchorage', 12400),"
        " ('RJTT', 'Tokyo Haneda', 35.5523, 139.7798, 35, 'JP', 'Asia/Tokyo', 11024),"
        " ('KXSR', 'Short Strip', 44.0, -70.0, 300, 'US', 'America/New_York', 4000)"));
}

// Leases another ship of a layout whose profile was read already, delivered at once to `icao`. Its airplane_id.
inline std::int64_t leaseShipAt(db::Database& db, const std::string& layout, const std::string& icao,
                                const std::string& flightNumber = "") {
    const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    const CatalogAirframe* a = catalog.airframe(layout);
    EXPECT_NE(a, nullptr) << layout;
    if (!a) return 0;
    const LeaseRequest request{std::nullopt, catalog.type(a->typeCode), a, flightNumber, icao,
                               testAirlineConfig().foundedOn};
    const LeaseResult result = leaseAirplane(db, request, Rates{}, 20);
    EXPECT_EQ(result.refusal, "");
    return result.airplaneId.value_or(0);
}

// A settled flight row, as settling writes it, for linking to a journey leg. Its flight_id.
inline std::int64_t insertFlownFlight(db::Database& db, std::int64_t airplaneId, const std::string& from,
                                      const std::string& to, const std::string& blockIn,
                                      const std::string& number = "1", int cargoLb = 0) {
    const std::string sql =
        "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
        " planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at,"
        " block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb) SELECT '" + blockIn + "', " +
        std::to_string(airplaneId) + ", '" + number + "', 'passenger', o.airport_id, d.airport_id, d.airport_id, " +
        std::to_string(cargoLb) + ", 4100, '2026-11-23T10:00:00Z', '2026-11-23T10:00:00Z', '" + blockIn +
        "', 0, 20000, 9400 FROM airport o, airport d WHERE o.icao_code = '" + from + "' AND d.icao_code = '" + to + "'";
    std::string error;
    EXPECT_TRUE(db.exec(sql, &error)) << error;
    return db.lastInsertRowId();
}

// "Around the World" on the test airline's own airports: KBFI–KSAN–KBFI–KSAN–KBFI in 737-800 Premium ships, leg 2
// connecting, numbered from 1200. Needs journey_store.h. Its journey_id.
inline std::int64_t createTestJourney(db::Database& db) {
    NewJourney j;
    j.name = "Around the World";
    j.layoutName = "737-800 Premium";
    j.startIcao = "KBFI";
    j.firstFlightNumber = 1200;
    j.legs = {{"KSAN", false}, {"KBFI", true}, {"KSAN", false}, {"KBFI", false}};
    j.createdAt = "2026-12-01T10:00:00Z";
    std::string error;
    const auto id = createJourney(db, j, &error);
    EXPECT_TRUE(id.has_value()) << error;
    return id.value_or(0);
}

inline db::Database testAirline() {
    db::Database db = db::Database::openInMemory();
    setUpTestAirline(db);
    return db;
}

}  // namespace blocktime::test
