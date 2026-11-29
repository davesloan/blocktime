// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Flight Summary's money (docs/dispatch.md "The flight summary", D-235, D-263): the settled lines on the dispatch
// report's ring and board, each line's working, and what moved since the dispatch report and why. The workings are
// worked out again from the accepted breakdown and the flight's stored block time and fuel (settleAccepted, as
// settling did); if they disagree with the ledger, the ledger's lines are shown without workings or changes.

#pragma once

#include <map>
#include <string>
#include <vector>

#include "airline_queries.h"
#include "pricing.h"
#include "sqlite_db.h"

namespace blocktime {

struct SettledChange {
    std::string id;   // a board id: the line's category, or "profit"
    Cents delta = 0;  // settled − accepted, signed as the lines are
    std::string tag;  // "+$30": a cost's is what was paid more; the profit's is signed ("−$60")
    std::string why;  // "+$30 vs the dispatch report: 4 minutes longer than planned"
};

// One per board id whose amount differs, in board order, the profit last.
std::vector<SettledChange> changesAtSettling(const Preview& accepted, long long plannedBlockS, int plannedFuelAddedLb,
                                             const Preview& settled, long long blockS, int fuelAddedLb);

struct SettledMoney {
    Preview money;  // the ledger's amounts; with each line's rate and quantities when `workings`
    bool workings = false;
    std::vector<SettledChange> changes;
    std::map<std::string, std::vector<std::string>> lines;  // each board id's working, one line of text each
};

SettledMoney settledMoney(db::Database& db, const FlightView& f);

}  // namespace blocktime
