// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// --demo's journeys (D-307), written into its scratch copy of the airline (D-226), never Dave's.

#pragma once

#include <string>

#include "sqlite_db.h"

namespace blocktime {

// Two journeys in the first delivered ship's layout: "Demo North Atlantic" (from where that ship is parked, by KBOS,
// BIKF and EIDW, leg 2 connecting) flying with its first two legs flown and the ship at BIKF, and "Demo West"
// (KSAN, KSLC, KABQ, KBFI) planned. False (with `error`) if there is no such ship or an airport is missing.
bool seedDemoJourneys(db::Database& db, std::string* error);

}  // namespace blocktime
