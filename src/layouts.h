// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Layouts and their SimBrief profiles (docs/ships.md, D-304, D-305). A layout is a row per layout in the aircraft
// files, written from them at start like aircraft_type, with its seats per cabin and hold shares. Its SimBrief profile
// (one per layout, its Internal ID unique) holds what the screenshot gave: weights, max cargo and limits. Every ship of
// the layout reads them, so a ship keeps only its own state.

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "catalog.h"
#include "fleet_rules.h"
#include "pricing.h"
#include "sqlite_db.h"

namespace blocktime {

// Upserts every catalog layout by name (its type and its cabins and holds replaced). A layout row the files no longer
// have is kept untouched: returned ships may still point at it. In one transaction.
bool syncCatalogLayouts(db::Database& db, const Catalog& catalog, std::string* error);

std::optional<std::int64_t> layoutId(db::Database& db, std::string_view name);
std::optional<std::int64_t> airplaneLayoutId(db::Database& db, std::int64_t airplaneId);
bool layoutHasProfile(db::Database& db, std::int64_t layoutId);

// A layout's SimBrief profile: its Internal ID, when it was read, and the values read (the reading's registration-free
// fields; maxPassengers is SimBrief's, the layout's seats when it was saved).
struct SimbriefProfile {
    std::string internalId, readAt;
    SimbriefReading values;
    AirplaneLimits limits;  // derived: max payload is MZFW - empty weight
};

std::optional<SimbriefProfile> layoutProfile(db::Database& db, std::int64_t layoutId);
// Writes the layout's profile, replacing the one it had. Call inside a transaction.
bool writeProfile(db::Database& db, std::int64_t layoutId, const std::string& internalId, const SimbriefReading& reading,
                  std::string_view readAt, std::string& error);
// The layout whose profile has this Internal ID, by name; nullopt if none.
std::optional<std::string> profileOwner(db::Database& db, std::string_view internalId);

std::vector<Cabin> layoutCabins(db::Database& db, std::int64_t layoutId);  // first, business, economy
// The layout's hold shares from its aircraft file (each maxLb a share of Max Cargo), main deck, forward, aft, bulk.
std::vector<Hold> layoutShares(db::Database& db, std::int64_t layoutId);
// The layout's holds: its shares split from its profile's Max Cargo (D-246); the bare shares without a profile.
std::vector<Hold> layoutHolds(db::Database& db, std::int64_t layoutId);

}  // namespace blocktime
