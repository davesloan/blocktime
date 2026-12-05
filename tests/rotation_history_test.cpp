// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A rotation's history on its page (docs/rotations.md "Screens", D-338): the settled background legs by Dave's local
// day, newest day first, with on-time counts and money.

#include <chrono>
#include <string>

#include <gtest/gtest.h>

#include "catalog.h"
#include "rates.h"
#include "rotation_config.h"
#include "rotation_engine.h"
#include "rotation_fixture.h"
#include "rotation_history.h"
#include "rotation_store.h"

using namespace blocktime;
using namespace std::chrono;

namespace {

class RotationHistory : public test::RotationFixture {
protected:
    // Ship 3 flies West Coast Hops' first day: six legs, all in on 4 Dec in Pacific time.
    void SetUp() override {
        RotationFixture::SetUp();
        std::string error;
        ASSERT_TRUE(assignShip(db_, journeyId_, 3, "2026-12-04T10:00:00Z", &error)) << error;
        RotationEngine engine(db_, catalog_);
        ASSERT_TRUE(engine.advanceTo(at("2026-12-05T10:00:00Z"), rates_, config_, &error)) << error;
        ASSERT_EQ(count("SELECT COUNT(*) FROM background_leg_settlement"), 6);
    }

    Catalog catalog_ = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    Rates rates_ = loadRates(BLOCKTIME_SOURCE_DIR "/config/rates.yaml", nullptr).value();
    RotationConfig config_ = readRotationConfig(BLOCKTIME_SOURCE_DIR "/config/rotations.yaml", nullptr).value();
};

}  // namespace

TEST_F(RotationHistory, ByDayOnTime) {
    // The engine flew all six on time; the third then parks 16 minutes after its schedule: 5 of 6 on time.
    ASSERT_EQ(count("SELECT COUNT(*) FROM background_leg b JOIN scheduled_leg s USING (scheduled_leg_id)"
                    " WHERE unixepoch(b.block_in_at) - unixepoch(s.scheduled_in_at) <= 15 * 60"),
              6);
    ASSERT_TRUE(db_.exec("UPDATE background_leg SET block_in_at = (SELECT strftime('%Y-%m-%dT%H:%M:%SZ',"
                         " s.scheduled_in_at, '+16 minutes') FROM scheduled_leg s"
                         " WHERE s.scheduled_leg_id = background_leg.scheduled_leg_id)"
                         " WHERE scheduled_leg_id = (SELECT scheduled_leg_id FROM scheduled_leg"
                         " ORDER BY scheduled_out_at LIMIT 1 OFFSET 2)"));
    const auto days = rotationHistory(db_, journeyId_, 15, locate_zone("America/Los_Angeles"));
    ASSERT_EQ(days.size(), 1u);
    const HistoryDay& d = days[0];
    EXPECT_EQ(d.date, "2026-12-04");
    ASSERT_EQ(d.legs.size(), 6u);
    EXPECT_EQ(d.onTime, 5);
    EXPECT_EQ(d.netCents, count("SELECT SUM(amount_cents) FROM ledger_line JOIN background_leg_money_line"
                                " USING (ledger_line_id)"));
    // In the day's order, as flown.
    EXPECT_EQ(d.legs[0].flightNumber, "1300");
    EXPECT_EQ(d.legs[0].originIcao, "KSLC");
    EXPECT_EQ(d.legs[0].destinationIcao, "KPHX");
    EXPECT_EQ(d.legs[0].shipLabel, "Ship 3");
    EXPECT_TRUE(d.legs[0].onTime);
    EXPECT_FALSE(d.legs[2].onTime);
    EXPECT_EQ(d.legs[2].originIcao, "KOAK");
    Cents sum = 0;
    for (const HistoryLeg& l : d.legs) sum += l.netCents;
    EXPECT_EQ(sum, d.netCents);
}

TEST_F(RotationHistory, NewestDayFirst) {
    std::string error;
    RotationEngine engine(db_, catalog_);
    ASSERT_TRUE(engine.advanceTo(at("2026-12-06T10:00:00Z"), rates_, config_, &error)) << error;
    const auto days = rotationHistory(db_, journeyId_, 15, locate_zone("America/Los_Angeles"));
    ASSERT_GE(days.size(), 2u);
    EXPECT_GT(days[0].date, days[1].date);
    EXPECT_TRUE(rotationHistory(db_, journeyId_ + 99, 15).empty());
}
