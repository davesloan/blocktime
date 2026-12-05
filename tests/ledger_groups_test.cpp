// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Money's ledger groups the background legs (D-337, milestone 21): one entry per rotation per local day of block in,
// its legs under it, newest first; Dave's own lines as before.

#include <algorithm>
#include <chrono>
#include <string>

#include <gtest/gtest.h>

#include "airline_queries.h"
#include "catalog.h"
#include "rates.h"
#include "rotation_config.h"
#include "rotation_engine.h"
#include "rotation_fixture.h"
#include "rotation_store.h"

using namespace blocktime;
using namespace std::chrono;

namespace {

class LedgerGroups : public test::RotationFixture {
protected:
    // Ship 3 flies West Coast Hops' first day: six legs out from 12:30Z on 4 Dec, the last in about 05:40Z on 5 Dec.
    void SetUp() override {
        RotationFixture::SetUp();
        std::string error;
        ASSERT_TRUE(assignShip(db_, journeyId_, 3, "2026-12-04T10:00:00Z", &error)) << error;
        RotationEngine engine(db_, catalog_);
        ASSERT_TRUE(engine.advanceTo(at("2026-12-05T10:00:00Z"), rates_, config_, &error)) << error;
        ASSERT_EQ(count("SELECT COUNT(*) FROM background_leg_settlement"), 6);
    }

    static std::vector<const LedgerView*> groups(const std::vector<LedgerView>& ledger) {
        std::vector<const LedgerView*> out;
        for (const LedgerView& l : ledger)
            if (!l.legs.empty()) out.push_back(&l);
        return out;
    }

    Catalog catalog_ = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    Rates rates_ = loadRates(BLOCKTIME_SOURCE_DIR "/config/rates.yaml", nullptr).value();
    RotationConfig config_ = readRotationConfig(BLOCKTIME_SOURCE_DIR "/config/rotations.yaml", nullptr).value();
};

}  // namespace

TEST_F(LedgerGroups, GroupsBackgroundLegs) {
    const auto ledger = listLedger(db_, locate_zone("America/Los_Angeles"));
    // Dave's lines stay one entry each.
    const int daveLines = count("SELECT COUNT(*) FROM ledger_line WHERE ledger_line_id NOT IN"
                                " (SELECT ledger_line_id FROM background_leg_money_line)");
    EXPECT_EQ(static_cast<int>(ledger.size()) - static_cast<int>(groups(ledger).size()), daveLines);
    // In Pacific time all six legs came in on 4 Dec: one group, at its last block in.
    const auto g = groups(ledger);
    ASSERT_EQ(g.size(), 1u);
    EXPECT_EQ(g[0]->text, "West Coast Hops · 4 Dec · 6 legs");
    EXPECT_EQ(g[0]->date, "4 Dec 2026");
    EXPECT_EQ(g[0]->postedAt, [&] {
        db::Statement q(db_, "SELECT MAX(block_in_at) FROM background_leg");
        return q.next() ? q.text(0) : std::string();
    }());
    EXPECT_EQ(g[0]->amountCents, count("SELECT SUM(amount_cents) FROM ledger_line JOIN background_leg_money_line"
                                       " USING (ledger_line_id)"));
    ASSERT_EQ(g[0]->legs.size(), 6u);
    EXPECT_EQ(g[0]->legs.front().text, "Ship 3 KPHX–KOAK");  // newest first: day 1's second loop
    EXPECT_EQ(g[0]->legs.back().text, "Ship 3 KSLC–KPHX");
    Cents legSum = 0;
    for (const LedgerLeg& l : g[0]->legs) legSum += l.netCents;
    EXPECT_EQ(legSum, g[0]->amountCents);
    EXPECT_TRUE(std::is_sorted(ledger.begin(), ledger.end(),
                               [](const LedgerView& a, const LedgerView& b) { return a.postedAt > b.postedAt; }));
}

TEST_F(LedgerGroups, LocalDaySplitsGroups) {
    // In UTC the day splits at midnight: the legs in before 5 Dec, and the rest.
    const int early = count("SELECT COUNT(*) FROM background_leg WHERE block_in_at < '2026-12-05'");
    ASSERT_GT(early, 0);
    ASSERT_LT(early, 6);
    const auto ledger = listLedger(db_, locate_zone("UTC"));
    const auto g = groups(ledger);
    ASSERT_EQ(g.size(), 2u);
    EXPECT_EQ(g[0]->text, "West Coast Hops · 5 Dec · " + std::to_string(6 - early) + " legs");
    EXPECT_EQ(g[1]->text, "West Coast Hops · 4 Dec · " + std::to_string(early) + " legs");
    EXPECT_NE(g[0]->groupKey, g[1]->groupKey);
}
