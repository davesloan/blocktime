// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <gtest/gtest.h>

#include "airline_db.h"
#include "airline_session.h"
#include "fleet_rules.h"
#include "leasing.h"
#include "rates.h"
#include "sqlite_db.h"

using namespace blocktime;
using namespace std::chrono;
namespace fs = std::filesystem;

namespace {

constexpr Date d(int y, unsigned m, unsigned day) { return Date{year{y}, month{m}, std::chrono::day{day}}; }

bool hasNoticeStartingWith(const AirlineSession& session, const std::string& prefix) {
    const auto& n = session.notices();
    return std::any_of(n.begin(), n.end(), [&](const std::string& s) { return s.rfind(prefix, 0) == 0; });
}

class AirlineSessionTest : public ::testing::Test {
protected:
    void SetUp() override {
        dir_ = fs::temp_directory_path() /
               ("blocktime-test-" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()));
        fs::remove_all(dir_);
        fs::create_directories(dir_);
        paths_ = {dir_ / "blocktime.db", BLOCKTIME_SOURCE_DIR "/data/aircraft", dir_ / "airline.yaml"};
    }
    void TearDown() override { fs::remove_all(dir_); }

    void copyConfig() {
        fs::copy_file(BLOCKTIME_SOURCE_DIR "/config/airline.example.yaml", paths_.airlineConfig);
    }

    void importKbfi() {
        AirlineDbOpen opened = openAirlineDatabase(paths_.database);
        ASSERT_TRUE(opened.db.has_value()) << opened.error;
        ASSERT_TRUE(opened.db->exec(
            "INSERT INTO airport (icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
            " longest_runway_ft) VALUES ('KBFI', 'Boeing Field', 47.53, -122.30, 21, 'US', 'America/Los_Angeles', 10007)"));
    }

    // Leases a BBJ2 on 22 Nov 2026 through the app's own leasing (D-242).
    void leaseOne(AirlineSession& session) {
        SimbriefReading r;
        r.internalId = "1_1";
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
        const LeaseRequest request{r, session.catalog().type("737-800 BBJ2"),
                                   session.catalog().airframe("737-800 BBJ2 VIP"), "", std::nullopt, d(2026, 11, 22)};
        ASSERT_NE(session.database(), nullptr);
        ASSERT_EQ(leaseAirplane(*session.database(), request, Rates{}, std::nullopt).refusal, "");
    }

    fs::path dir_;
    AirlinePaths paths_;
    std::ostringstream warnings_;
};

}  // namespace

TEST_F(AirlineSessionTest, FreshStartHasTheAirlineAndNoAirplanes) {
    copyConfig();
    importKbfi();
    AirlineSession session = AirlineSession::start(paths_, d(2026, 11, 22));
    EXPECT_TRUE(session.notices().empty()) << session.notices().front();
    EXPECT_EQ(session.airlineName(), "BlockTime Air");
    EXPECT_TRUE(session.airplanes().empty());
    EXPECT_EQ(session.cash(), 0);  // an airline starts at $0 (D-288)
    EXPECT_TRUE(session.ledger().empty());
    EXPECT_EQ(session.catalog().types.size(), 6u);
}

TEST_F(AirlineSessionTest, LogbookFromTheDatabase) {
    copyConfig();
    importKbfi();
    AirlineSession session = AirlineSession::start(paths_, d(2026, 11, 22));
    EXPECT_EQ(session.logbook().total.flights, 0);
    leaseOne(session);
    ASSERT_TRUE(session.database()->exec(
        "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
        " planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at,"
        " block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb)"
        " SELECT 'a', airplane_id, '1', 'vip', 1, 1, 1, 0, 4100, '2026-11-23T00:00:00Z',"
        " '2026-11-23T01:00:00Z', '2026-11-23T03:00:00Z', 0, 20000, 5000 FROM airplane"));
    const Logbook book = session.logbook();
    EXPECT_EQ(book.total.flights, 1);
    EXPECT_EQ(book.families[0].blockSeconds, 7200);
}

TEST_F(AirlineSessionTest, MissingConfigIsANotice) {
    importKbfi();
    AirlineSession session = AirlineSession::start(paths_, d(2026, 11, 22));
    EXPECT_TRUE(hasNoticeStartingWith(session, "No airline.yaml in ")) << ::testing::PrintToString(session.notices());
    EXPECT_EQ(session.airlineName(), "");
    EXPECT_TRUE(session.airplanes().empty());
    EXPECT_EQ(session.cash(), 0);
}

TEST_F(AirlineSessionTest, BadConfigStillShowsTheDatabase) {
    copyConfig();
    importKbfi();
    {
        AirlineSession first = AirlineSession::start(paths_, d(2026, 11, 22));
        leaseOne(first);
    }
    std::ofstream(paths_.airlineConfig) << "airline:\n  name: X\n icao: BTA\n";

    AirlineSession again = AirlineSession::start(paths_, d(2026, 11, 22));
    EXPECT_TRUE(hasNoticeStartingWith(again, "airline.yaml line ")) << ::testing::PrintToString(again.notices());
    EXPECT_EQ(again.airplanes().size(), 1u);
    EXPECT_TRUE(again.ledger().empty());  // leasing charges nothing (D-284)
    EXPECT_EQ(again.cash(), 0);
}

// D-284: nothing falls due while Dave isn't flying.
TEST_F(AirlineSessionTest, TickChargesNothing) {
    copyConfig();
    importKbfi();
    AirlineSession session = AirlineSession::start(paths_, d(2026, 12, 21));
    leaseOne(session);
    session.tick(d(2027, 2, 22));
    EXPECT_TRUE(session.ledger().empty());
    EXPECT_EQ(session.cash(), 0);
    EXPECT_EQ(session.airplanes().size(), 1u);
}

TEST_F(AirlineSessionTest, NoAirportsIsANotice) {
    copyConfig();
    AirlineSession session = AirlineSession::start(paths_, d(2026, 11, 22));
    EXPECT_TRUE(hasNoticeStartingWith(session, "No airport data yet. Run blocktime-import (README)."));
    EXPECT_TRUE(session.airplanes().empty());
}

TEST_F(AirlineSessionTest, TestDatabaseSetAsideIsANotice) {
    copyConfig();
    {
        std::string error;
        auto old = db::Database::open(paths_.database, &error);
        ASSERT_TRUE(old.has_value()) << error;
        ASSERT_TRUE(old->exec("CREATE TABLE airframes (registration TEXT); PRAGMA user_version = 1;"));
    }
    AirlineSession session = AirlineSession::start(paths_, d(2026, 11, 22));
    EXPECT_TRUE(hasNoticeStartingWith(session, "The Qt test's database was set aside as blocktime.test-schema.db."));
}

TEST_F(AirlineSessionTest, TickReportsWhetherAnythingChanged) {
    copyConfig();
    importKbfi();
    AirlineSession session = AirlineSession::start(paths_, d(2026, 12, 21));
    leaseOne(session);
    EXPECT_FALSE(session.tick(d(2026, 12, 21)));
    EXPECT_FALSE(session.tick(d(2026, 12, 22)));  // a lease month no longer exists (D-284)
}

TEST_F(AirlineSessionTest, GateContextFromCatalogAndConfig) {
    copyConfig();
    importKbfi();
    AirlineSession session = AirlineSession::start(paths_, d(2026, 11, 22));
    const auto vip = session.gateContext("737-800 BBJ2", FlightKind::Vip, "KPDX");
    ASSERT_TRUE(vip.has_value());
    EXPECT_DOUBLE_EQ(vip->wingspanM, 35.8);
    EXPECT_EQ(vip->use, SpotUse::Gate);
    EXPECT_EQ(vip->preferred, (std::vector<std::string>{"D14"}));  // airline.example.yaml
    const auto charter = session.gateContext("737-800 BBJ2", FlightKind::Charter, "KSAN");
    ASSERT_TRUE(charter.has_value());
    EXPECT_EQ(charter->use, SpotUse::Ramp);
    EXPECT_TRUE(charter->preferred.empty());
    EXPECT_FALSE(session.gateContext("A320", FlightKind::Passenger, "KPDX").has_value());
}

TEST_F(AirlineSessionTest, JourneysFromTheDatabase) {  // D-307
    copyConfig();
    importKbfi();
    AirlineSession session = AirlineSession::start(paths_, d(2026, 11, 22));
    EXPECT_TRUE(session.journeys().empty());
    ASSERT_TRUE(session.database()->exec(
        "INSERT INTO journey (name, layout_id, start_airport_id, first_flight_number, created_at)"
        " SELECT 'Around the World', layout_id, 1, 1200, '2026-12-01T10:00:00Z' FROM layout LIMIT 1"));
    ASSERT_EQ(session.journeys().size(), 1u);
    EXPECT_EQ(session.journeys()[0].name, "Around the World");
    EXPECT_TRUE(session.journeyMeasurements(session.journeys()[0].id).empty()) << "nothing flown";
    EXPECT_TRUE(session.journeyMeasurements(999).empty()) << "no such journey";
}
