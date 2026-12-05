// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// --demo's rotation (D-338): Demo Pacific (seedDemoJourneys) with up to two idle ships of its layout, moved to its
// start and assigned two days ago, then flown to now with the engine, so the rotation's page, Fleet and Money have
// something to show. Demo only: it moves ships, so it runs on the scratch copy alone (D-226).

#pragma once

#include <chrono>
#include <string>

#include "catalog.h"
#include "rates.h"
#include "rotation_config.h"
#include "sqlite_db.h"

namespace blocktime {

bool seedDemoRotation(db::Database& db, const Catalog& catalog, const Rates& rates, const RotationConfig& config,
                      std::chrono::sys_seconds now, std::string* error);

}  // namespace blocktime
