// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The summary's milestones (D-261): worked out from the database whenever they're shown, never stored. At most three,
// in this order: the arrival count at the airport landed at ("First arrival at KSJC", then the 5th, 10th, 25th, 50th,
// 100th and every further 100th), "Smoothest landing in the <type> so far" and "Best score so far", each needing an
// earlier flight to beat. "So far" means flights blocked in before this one.

#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "sqlite_db.h"

namespace blocktime {

std::vector<std::string> flightMilestones(db::Database& db, std::string_view logFlightId);

}  // namespace blocktime
