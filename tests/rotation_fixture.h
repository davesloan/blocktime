// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Milestone 21's test airline (D-328, D-338): "West Coast Hops" KSLC–KPHX–KOAK–KPDX–KSLC in 737-800 Premium ships,
// every leg flown by Ship 2 with phases, services, cabins and fuel, and Ships 3–5 of that layout parked at KSLC.

#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "dates.h"
#include "journey_store.h"
#include "test_airline.h"

namespace blocktime::test {

class RotationFixture : public ::testing::Test {
protected:
    void SetUp() override {
        setUpTestAirline(db_);
        addJourneyAirports(db_);
        ASSERT_TRUE(db_.exec(
            "INSERT INTO airport (icao_code, name, latitude, longitude, elevation_ft, country_code, time_zone,"
            " longest_runway_ft) VALUES"
            " ('KPHX', 'Phoenix Sky Harbor', 33.4343, -112.0116, 1135, 'US', 'America/Phoenix', 11489),"
            " ('KOAK', 'Oakland', 37.7213, -122.2208, 9, 'US', 'America/Los_Angeles', 10520),"
            " ('KPDX', 'Portland', 45.5887, -122.5975, 31, 'US', 'America/Los_Angeles', 11000),"
            " ('KDEN', 'Denver', 39.8617, -104.6731, 5434, 'US', 'America/Denver', 16000)"));
        for (int i = 0; i < 3; ++i) ships_.push_back(leaseShipAt(db_, "737-800 Premium", "KSLC"));
        ASSERT_EQ(ships_, (std::vector<std::int64_t>{3, 4, 5}));
        journeyId_ = createLoop("West Coast Hops", 1300);
        const auto j = loadJourney(db_, journeyId_);
        ASSERT_TRUE(j.has_value());
        for (std::size_t i = 0; i < j->legs.size(); ++i) flyLeg(j->legs[i], static_cast<int>(i));
        ASSERT_EQ(loadJourney(db_, journeyId_)->state, JourneyState::Complete);
    }

    // KSLC–KPHX–KOAK–KPDX–KSLC in 737-800 Premium, nothing connecting unless `connecting` lists legs (1-based).
    std::int64_t createLoop(const std::string& name, int firstNumber, std::vector<int> connecting = {},
                            const std::string& layout = "737-800 Premium") {
        NewJourney n;
        n.name = name;
        n.layoutName = layout;
        n.startIcao = "KSLC";
        n.firstFlightNumber = firstNumber;
        const char* stops[] = {"KPHX", "KOAK", "KPDX", "KSLC"};
        for (int k = 0; k < 4; ++k) {
            const bool c = std::find(connecting.begin(), connecting.end(), k + 1) != connecting.end();
            n.legs.push_back({stops[k], c});
        }
        n.createdAt = "2026-11-15T10:00:00Z";
        std::string error;
        const auto id = createJourney(db_, n, &error);
        EXPECT_TRUE(id.has_value()) << error;
        return id.value_or(0);
    }

    // The journey flight of a leg, as settling writes it: 1:45 block (taxi out 6 min, airborne 95, taxi in 4), 12
    // first and 138 economy, 2,000 lb cargo, fuel 4,000 on record, 18,000 out, 9,000 in, and its services.
    void flyLeg(const JourneyLegView& leg, int day) {
        const std::string date = std::format("2026-11-{:02}", 20 + day);
        const auto t = [&](int minutes) {
            return formatInstant(parseInstant(date + "T16:00:00Z").value() + std::chrono::minutes(minutes));
        };
        std::string error;
        ASSERT_TRUE(db_.exec(
            "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
            " planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at,"
            " block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb, origin_parking,"
            " arrival_parking) SELECT '" + t(0) + "', 2, '" + leg.flightNumber + "', 'passenger', o.airport_id,"
            " d.airport_id, d.airport_id, 2000, 4100, '" + t(-120) + "', '" + t(0) + "', '" + t(105) + "', 4000,"
            " 18000, 9000, 'Gate " + leg.originIcao.substr(1) + "', 'Gate " + leg.destinationIcao.substr(1) + "'"
            " FROM airport o, airport d WHERE o.icao_code = '" + leg.originIcao + "' AND d.icao_code = '" +
            leg.destinationIcao + "'", &error)) << error;
        const std::string f = std::to_string(db_.lastInsertRowId());
        const std::pair<const char*, int> phases[] = {{"pushback", 0}, {"taxi_out", 2},  {"takeoff", 6},
                                                      {"climb", 7},    {"cruise", 30},   {"descent", 80},
                                                      {"approach", 95}, {"landing", 101}, {"taxi_in", 102},
                                                      {"arrived", 105}};
        int seq = 0;
        for (const auto& [phase, minute] : phases) {
            ASSERT_TRUE(db_.exec("INSERT INTO flight_phase VALUES (" + f + ", " + std::to_string(seq++) + ", '" +
                                 phase + "', '" + t(minute) + "')"));
        }
        ASSERT_TRUE(db_.exec(
            "INSERT INTO flight_service (flight_id, service, started_at, ended_at) VALUES"
            " (" + f + ", 'catering', '" + t(-60) + "', '" + t(-40) + "'),"
            " (" + f + ", 'refuelling', '" + t(-55) + "', '" + t(-40) + "'),"
            " (" + f + ", 'boarding', '" + t(-30) + "', '" + t(-5) + "'),"
            " (" + f + ", 'deboarding', '" + t(107) + "', '" + t(122) + "');"
            "INSERT INTO flight_cabin VALUES (" + f + ", 'first', 12), (" + f + ", 'economy', 138);"
            "INSERT INTO journey_leg_flight VALUES (" + std::to_string(leg.id) + ", " + f + ")"));
    }

    void moveShip(std::int64_t ship, const std::string& icao) {
        ASSERT_TRUE(db_.exec("UPDATE airplane SET location_airport_id = (SELECT airport_id FROM airport WHERE"
                             " icao_code = '" + icao + "') WHERE airplane_id = " + std::to_string(ship)));
    }

    int count(const std::string& sql) {
        db::Statement q(db_, sql);
        EXPECT_TRUE(q.next()) << sql;
        return static_cast<int>(q.integer(0));
    }

    static std::chrono::sys_seconds at(const char* text) { return parseInstant(text).value(); }

    db::Database db_ = db::Database::openInMemory();
    std::vector<std::int64_t> ships_;
    std::int64_t journeyId_ = 0;
};

}  // namespace blocktime::test
