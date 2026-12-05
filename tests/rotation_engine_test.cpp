// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The rotation engine (docs/rotations.md "Ships and the engine", D-330, D-331, D-338) on West Coast Hops. The careful
// tests are the ones D-332 keeps: a departed leg's record is never deleted, and catch-up writes the same rows as
// running live.

#include <filesystem>
#include <functional>
#include <string>

#include <gtest/gtest.h>

#include "airline_queries.h"
#include "catalog.h"
#include "rates.h"
#include "rotation_engine.h"
#include "rotation_fixture.h"
#include "rotation_store.h"

using namespace blocktime;
using namespace std::chrono;

namespace {

class RotationEngineTest : public test::RotationFixture {
protected:
    // A second airline, the same as this one so far.
    db::Database copy(const char* name) {
        const auto file = std::filesystem::temp_directory_path() / (std::string("blocktime-engine-") + name + ".db");
        std::filesystem::remove(file);
        EXPECT_TRUE(db_.exec("VACUUM INTO '" + file.generic_string() + "'"));
        std::string error;
        auto d = db::Database::open(file, &error);
        EXPECT_TRUE(d.has_value()) << error;
        EXPECT_TRUE(d->exec("PRAGMA foreign_keys = ON"));
        files_.push_back(file);
        return std::move(*d);
    }
    void TearDown() override {
        for (const auto& f : files_) std::filesystem::remove(f);
    }

    std::optional<EngineStep> advance(db::Database& d, const char* to, RotationEngine* engine = nullptr) {
        RotationEngine own(d, catalog_);
        RotationEngine& e = engine ? *engine : own;
        std::string error;
        const auto step = e.advanceTo(at(to), rates_, config_, &error);
        EXPECT_TRUE(step.has_value() || engine) << error;
        return step;
    }
    std::optional<EngineStep> advance(const char* to) { return advance(db_, to); }

    void assign(std::int64_t ship, const char* now = "2026-12-04T10:00:00Z", db::Database* d = nullptr) {
        std::string error;
        ASSERT_TRUE(assignShip(d ? *d : db_, journeyId_, ship, now, &error)) << error;
    }

    static int countIn(db::Database& d, const std::string& sql) {
        db::Statement q(d, sql);
        EXPECT_TRUE(q.next()) << sql;
        return static_cast<int>(q.integer(0));
    }
    static std::string text(db::Database& d, const std::string& sql) {
        db::Statement q(d, sql);
        return q.next() ? q.text(0) : std::string();
    }
    // Every rotation table, the ledger and the ships' places, as sorted text.
    static std::string dump(db::Database& d) {
        std::string out;
        for (const char* table : {"rotation_ship", "ship_day", "scheduled_leg", "scheduled_leg_cabin",
                                  "background_leg", "background_leg_phase", "background_leg_settlement",
                                  "background_leg_money_line", "ledger_line"}) {
            db::Statement cols(d, std::string("SELECT group_concat(name, \" || '|' || \") FROM pragma_table_info('") +
                                      table + "')");
            if (!cols.next()) continue;
            db::Statement q(d, "SELECT " + cols.text(0) + " FROM " + table + " ORDER BY 1");
            out += std::string(table) + ":\n";
            while (q.next()) out += q.text(0) + "\n";
        }
        db::Statement a(d, "SELECT airplane_id || '|' || location_airport_id || '|' || fuel_on_board_lb FROM airplane"
                           " ORDER BY airplane_id");
        while (a.next()) out += a.text(0) + "\n";
        return out;
    }
    std::string locationOf(db::Database& d, std::int64_t ship) {
        return text(d, "SELECT p.icao_code FROM airplane a JOIN airport p ON p.airport_id = a.location_airport_id"
                       " WHERE a.airplane_id = " + std::to_string(ship));
    }

    Catalog catalog_ = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    Rates rates_ = loadRates(BLOCKTIME_SOURCE_DIR "/config/rates.yaml", nullptr).value();
    RotationConfig config_ = readRotationConfig(BLOCKTIME_SOURCE_DIR "/config/rotations.yaml", nullptr).value();
    std::vector<std::filesystem::path> files_;
};


TEST_F(RotationEngineTest, ADay) {
    const double hoursBefore = hoursFlown(db_).value();
    const int flightsBefore = count("SELECT COUNT(*) FROM flight");
    assign(3);
    // Assigned at 3 AM in Salt Lake City: its day is made at once, and the curfew leaves it empty.
    const auto first = advance("2026-12-04T10:00:00Z");
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->daysMade, 1);
    EXPECT_EQ(count("SELECT COUNT(*) FROM ship_day"), 1);
    EXPECT_EQ(count("SELECT COUNT(*) FROM scheduled_leg"), 0);

    const auto day = advance("2026-12-05T10:00:00Z");
    ASSERT_TRUE(day.has_value());
    EXPECT_EQ(count("SELECT COUNT(*) FROM ship_day"), 2);
    EXPECT_EQ(text(db_, "SELECT MAX(dispatched_at) FROM ship_day"), "2026-12-04T12:30:00Z");
    EXPECT_EQ(count("SELECT COUNT(*) FROM scheduled_leg"), 6);
    EXPECT_EQ(count("SELECT COUNT(*) FROM background_leg"), 6);
    EXPECT_EQ(count("SELECT COUNT(*) FROM background_leg_settlement"), 6);
    EXPECT_EQ(day->legsSettled, 6);
    EXPECT_EQ(locationOf(db_, 3), "KOAK");
    EXPECT_EQ(count("SELECT COUNT(*) FROM background_leg b JOIN airplane a ON a.airplane_id = 3"
                    " WHERE b.block_in_at = (SELECT MAX(block_in_at) FROM background_leg)"
                    " AND a.fuel_on_board_lb = b.fuel_in_lb"),
              1);
    // Each leg posted its admin fees and the usual lines at its block in.
    EXPECT_EQ(count("SELECT COUNT(*) FROM background_leg b JOIN background_leg_money_line m USING (scheduled_leg_id)"
                    " JOIN ledger_line l USING (ledger_line_id) WHERE l.category = 'admin_fees'"
                    " AND l.posted_at = b.block_in_at"),
              6);
    EXPECT_EQ(count("SELECT COUNT(*) FROM ledger_line l JOIN background_leg_money_line m USING (ledger_line_id)"
                    " JOIN background_leg b USING (scheduled_leg_id) WHERE l.posted_at <> b.block_in_at"),
              0);
    EXPECT_GT(count("SELECT COUNT(*) FROM ledger_line WHERE category = 'economy_fares'"), 5);
    EXPECT_EQ(cashCents(db_), count("SELECT SUM(amount_cents) FROM ledger_line"));
    // Background legs are never Dave's flights (D-114).
    EXPECT_EQ(count("SELECT COUNT(*) FROM flight"), flightsBefore);
    EXPECT_DOUBLE_EQ(hoursFlown(db_).value(), hoursBefore);
    // Its next day is 5:30 AM in Oakland, 13:30Z: not yet.
    EXPECT_FALSE(advance("2026-12-05T13:29:00Z")->daysMade);
}

TEST_F(RotationEngineTest, StepsEqualOneJump) {
    assign(3);
    assign(4);
    db::Database b = copy("steps");
    ASSERT_TRUE(advance(db_, "2026-12-07T10:00:00Z").has_value());
    for (auto t = at("2026-12-04T10:00:00Z"); t <= at("2026-12-07T10:00:00Z"); t += minutes(37)) {
        RotationEngine e(b, catalog_);
        std::string error;
        ASSERT_TRUE(e.advanceTo(t, rates_, config_, &error).has_value()) << error;
    }
    RotationEngine e(b, catalog_);
    ASSERT_TRUE(e.advanceTo(at("2026-12-07T10:00:00Z"), rates_, config_, nullptr).has_value());
    EXPECT_GT(count("SELECT COUNT(*) FROM background_leg_settlement"), 20);
    EXPECT_EQ(dump(b), dump(db_));
}

TEST_F(RotationEngineTest, PausedSpanCatchesUpIdentically) {
    assign(3);
    db::Database b = copy("paused");
    ASSERT_TRUE(advance(db_, "2026-12-06T10:00:00Z").has_value());
    // B runs every 10 minutes, except for 6 hours mid-day while Dave records.
    for (auto t = at("2026-12-04T10:00:00Z"); t <= at("2026-12-06T10:00:00Z"); t += minutes(10)) {
        if (t > at("2026-12-04T16:00:00Z") && t < at("2026-12-04T22:00:00Z")) continue;
        RotationEngine e(b, catalog_);
        ASSERT_TRUE(e.advanceTo(t, rates_, config_, nullptr).has_value());
    }
    EXPECT_EQ(dump(b), dump(db_));
}

TEST_F(RotationEngineTest, TwoShipsSpaced) {
    assign(3);
    assign(4);
    ASSERT_TRUE(advance("2026-12-04T12:30:00Z").has_value());
    EXPECT_EQ(text(db_, "SELECT MIN(s.scheduled_out_at) FROM scheduled_leg s JOIN ship_day d USING (ship_day_id)"
                        " WHERE d.airplane_id = 3"),
              "2026-12-04T12:30:00Z");
    EXPECT_EQ(text(db_, "SELECT MIN(s.scheduled_out_at) FROM scheduled_leg s JOIN ship_day d USING (ship_day_id)"
                        " WHERE d.airplane_id = 4"),
              "2026-12-04T14:20:00Z");
}

TEST_F(RotationEngineTest, RemoveAfterCurrentLeg) {
    assign(3);
    ASSERT_TRUE(advance("2026-12-04T16:00:00Z").has_value());
    ASSERT_EQ(count("SELECT COUNT(*) FROM background_leg"), 2) << "leg 2 airborne";
    ASSERT_EQ(count("SELECT COUNT(*) FROM background_leg_settlement"), 1);
    std::string error;
    ASSERT_TRUE(removeShip(db_, 3, &error)) << error;
    const auto step = advance("2026-12-05T16:00:00Z");
    ASSERT_TRUE(step.has_value());
    EXPECT_EQ(step->shipsFreed, 1);
    EXPECT_EQ(count("SELECT COUNT(*) FROM background_leg_settlement"), 2) << "leg 2 still settles";
    EXPECT_EQ(count("SELECT COUNT(*) FROM rotation_ship"), 0);
    EXPECT_EQ(locationOf(db_, 3), "KOAK");
    EXPECT_EQ(count("SELECT COUNT(*) FROM background_leg"), 2);
    EXPECT_EQ(count("SELECT COUNT(*) FROM scheduled_leg"), 2) << "the day's later legs are gone";
    EXPECT_EQ(rotationFlyRefusal(db_, 3), "");
}

TEST_F(RotationEngineTest, PauseStopsAtGate) {
    assign(3);
    ASSERT_TRUE(advance("2026-12-04T14:50:00Z").has_value());
    ASSERT_EQ(count("SELECT COUNT(*) FROM background_leg_settlement"), 1);
    std::string error;
    ASSERT_TRUE(pauseShip(db_, 3, &error)) << error;
    ASSERT_TRUE(advance("2026-12-06T14:50:00Z").has_value());
    EXPECT_EQ(count("SELECT COUNT(*) FROM background_leg"), 1);
    EXPECT_EQ(count("SELECT COUNT(*) FROM ship_day"), 2) << "no day while paused";
    EXPECT_EQ(count("SELECT COUNT(*) FROM scheduled_leg"), 1) << "the undeparted legs went";
    EXPECT_EQ(locationOf(db_, 3), "KPHX");
    // Resumed at 11 AM in Phoenix: a day at once, from KPHX's leg.
    ASSERT_TRUE(resumeShip(db_, 3, "2026-12-06T18:00:00Z", &error)) << error;
    const auto step = advance("2026-12-06T18:00:00Z");
    ASSERT_TRUE(step.has_value());
    EXPECT_EQ(step->daysMade, 1);
    EXPECT_EQ(text(db_, "SELECT p.icao_code FROM scheduled_leg s JOIN ship_day d USING (ship_day_id)"
                        " JOIN journey_leg l USING (journey_leg_id) JOIN airport p"
                        " ON p.airport_id = l.destination_airport_id WHERE d.dispatched_at = '2026-12-06T18:00:00Z'"
                        " ORDER BY s.day_seq LIMIT 1"),
              "KOAK");
}

// Paused in the air (review, milestone 21): Dave can't fly it until its leg parks, or the leg's settle would move it
// from under his flight.
TEST_F(RotationEngineTest, PausedInTheAirCantBeFlownUntilItParks) {
    assign(3);
    ASSERT_TRUE(advance("2026-12-04T13:00:00Z").has_value());
    ASSERT_EQ(count("SELECT COUNT(*) FROM background_leg"), 1);
    ASSERT_EQ(count("SELECT COUNT(*) FROM background_leg_settlement"), 0);
    std::string error;
    ASSERT_TRUE(pauseShip(db_, 3, &error)) << error;
    const std::string refusal = rotationFlyRefusal(db_, 3);
    EXPECT_NE(refusal.find("Ship 3 is flying KSLC–KPHX"), std::string::npos) << refusal;
    ASSERT_TRUE(advance("2026-12-04T15:00:00Z").has_value());
    EXPECT_EQ(locationOf(db_, 3), "KPHX");
    EXPECT_EQ(rotationFlyRefusal(db_, 3), "");
}

TEST_F(RotationEngineTest, CurfewDropsLateLegs) {
    config_.taxiOutLongChance = 1;
    config_.taxiOutLongMinMin = 60;
    config_.taxiOutLongMaxMin = 60;
    config_.slackMin = 1;
    assign(3);
    ASSERT_TRUE(advance("2026-12-04T12:30:00Z").has_value());
    const int planned = count("SELECT COUNT(*) FROM scheduled_leg");
    ASSERT_GE(planned, 6);
    const auto step = advance("2026-12-05T13:00:00Z");
    ASSERT_TRUE(step.has_value());
    EXPECT_GT(step->legsDropped, 0);
    const int left = count("SELECT COUNT(*) FROM scheduled_leg s JOIN ship_day d USING (ship_day_id)"
                           " WHERE d.dispatched_at = '2026-12-04T12:30:00Z'");
    EXPECT_LT(left, planned);
    EXPECT_EQ(count("SELECT COUNT(*) FROM scheduled_leg s WHERE NOT EXISTS (SELECT 1 FROM background_leg b WHERE"
                    " b.scheduled_leg_id = s.scheduled_leg_id) AND s.ship_day_id = (SELECT ship_day_id FROM ship_day"
                    " WHERE dispatched_at = '2026-12-04T12:30:00Z')"),
              0)
        << "every leg left in the day departed";
    // The next day starts where the ship is.
    EXPECT_EQ(text(db_, "SELECT p.icao_code FROM ship_day d JOIN scheduled_leg s USING (ship_day_id)"
                        " JOIN journey_leg l USING (journey_leg_id) JOIN journey_leg prev"
                        " ON prev.journey_id = l.journey_id AND prev.seq = (CASE WHEN l.seq = 1 THEN 4 ELSE l.seq - 1"
                        " END) JOIN airport p ON p.airport_id = prev.destination_airport_id"
                        " WHERE d.dispatched_at > '2026-12-04T12:30:00Z' AND s.day_seq = 1 ORDER BY d.dispatched_at"
                        " LIMIT 1"),
              text(db_, "SELECT p.icao_code FROM scheduled_leg s JOIN background_leg b USING (scheduled_leg_id)"
                        " JOIN journey_leg l USING (journey_leg_id) JOIN airport p"
                        " ON p.airport_id = l.destination_airport_id JOIN ship_day d USING (ship_day_id)"
                        " WHERE d.dispatched_at = '2026-12-04T12:30:00Z' ORDER BY b.block_out_at DESC LIMIT 1"));
}

TEST_F(RotationEngineTest, SettleIsOneTransaction) {
    assign(3);
    RotationEngine engine(db_, catalog_);
    engine.failBeforeAirplaneMove = [] { return true; };
    std::string error;
    EXPECT_FALSE(engine.advanceTo(at("2026-12-04T15:00:00Z"), rates_, config_, &error).has_value());
    EXPECT_FALSE(error.empty());
    EXPECT_EQ(count("SELECT COUNT(*) FROM background_leg_settlement"), 0);
    EXPECT_EQ(count("SELECT COUNT(*) FROM ledger_line"), 0);
    EXPECT_EQ(count("SELECT COUNT(*) FROM background_leg_money_line"), 0);
    EXPECT_EQ(locationOf(db_, 3), "KSLC");
    engine.failBeforeAirplaneMove = nullptr;
    ASSERT_TRUE(engine.advanceTo(at("2026-12-04T15:00:00Z"), rates_, config_, &error).has_value()) << error;
    EXPECT_EQ(count("SELECT COUNT(*) FROM background_leg_settlement"), 1);
    const int lines = count("SELECT COUNT(*) FROM ledger_line");
    EXPECT_GT(lines, 5);
    ASSERT_TRUE(engine.advanceTo(at("2026-12-04T15:00:00Z"), rates_, config_, &error).has_value());
    EXPECT_EQ(count("SELECT COUNT(*) FROM ledger_line"), lines) << "settled once";
    EXPECT_EQ(locationOf(db_, 3), "KPHX");
}

TEST_F(RotationEngineTest, DepartedLegsNeverDeleted) {
    assign(3);
    assign(4);
    int departed = 0;
    const auto check = [&] {
        const int now = count("SELECT COUNT(*) FROM background_leg");
        EXPECT_GE(now, departed);
        departed = now;
    };
    std::string error;
    ASSERT_TRUE(advance("2026-12-04T16:00:00Z").has_value());
    check();
    ASSERT_TRUE(pauseShip(db_, 3, &error)) << error;
    ASSERT_TRUE(advance("2026-12-04T20:00:00Z").has_value());
    check();
    ASSERT_TRUE(removeShip(db_, 4, &error)) << error;
    ASSERT_TRUE(advance("2026-12-05T20:00:00Z").has_value());
    check();
    ASSERT_TRUE(removeShip(db_, 3, &error)) << error;
    ASSERT_TRUE(advance("2026-12-06T20:00:00Z").has_value());
    check();
    EXPECT_GE(departed, 3);
    EXPECT_EQ(count("SELECT COUNT(*) FROM background_leg b WHERE NOT EXISTS (SELECT 1 FROM background_leg_settlement"
                    " s WHERE s.scheduled_leg_id = b.scheduled_leg_id)"),
              0);
}

TEST_F(RotationEngineTest, HoursAsOfTheLeg) {
    assign(3);
    db::Database later = copy("later"), earlier = copy("earlier");
    // A long flight of Dave's that blocked in after leg 1's block in, and one before it.
    test::insertFlownFlight(later, 2, "KBFI", "KSAN", "2026-12-04T14:55:00Z");
    test::insertFlownFlight(earlier, 2, "KBFI", "KSAN", "2026-12-04T11:00:00Z");
    const auto admin = [&](db::Database& d) {
        RotationEngine e(d, catalog_);
        EXPECT_TRUE(e.advanceTo(at("2026-12-04T15:00:00Z"), rates_, config_, nullptr).has_value());
        return countIn(d, "SELECT amount_cents FROM ledger_line WHERE category = 'admin_fees'");
    };
    const int base = admin(db_);
    EXPECT_EQ(admin(later), base);
    EXPECT_GT(admin(earlier), base) << "more hours, smaller fees (less negative)";
}

}  // namespace
