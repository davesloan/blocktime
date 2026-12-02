// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Migration 16's reset (docs/money.md "The reset", D-288): Dave's airline started again from $0, every settled flight
// priced once more under milestone 18's rules. It runs as the migration's C++ step, inside its transaction.

#pragma once

#include <string>

#include "rates.h"
#include "sqlite_db.h"

namespace blocktime {

// Milestone 18's rates, written here as literals so the reset gives the same answer whenever it runs. Equal to
// Rates{}'s defaults at release (a test checks it), but never read from them or from rates.yaml.
Rates resetRates();

// Prices every flight again in flight_id order (the ledger must already be empty): a flight accepted on the dispatch
// report gets its accepted breakdown replaced by the new rates' preview from its own plan, then settles from it as
// settling does (settleAccepted); any other flight is priced as settled, with its real block time and fuel added. The
// lines are posted at the flight's block-in time. False with *error on a database failure. It runs inside migration
// 16, so it reads schema 16's tables (airplane_cabin, airplane_limits) and must never move to later ones.
bool resetFlightMoney(db::Database& db, std::string* error);

}  // namespace blocktime
