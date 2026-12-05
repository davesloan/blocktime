// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "demo_rotation.h"

#include <vector>

#include "dates.h"
#include "rotation_engine.h"
#include "rotation_store.h"

namespace blocktime {

bool seedDemoRotation(db::Database& db, const Catalog& catalog, const Rates& rates, const RotationConfig& config,
                      std::chrono::sys_seconds now, std::string* error) {
    const auto fail = [&](std::string message) {
        if (error) *error = std::move(message);
        return false;
    };
    db::Statement j(db, "SELECT journey_id, layout_id, start_airport_id FROM journey WHERE name = 'Demo Pacific'");
    if (!j.next()) return fail("Demo Pacific isn't in the copy");
    const std::int64_t journeyId = j.integer(0), layoutId = j.integer(1), start = j.integer(2);
    db::Statement q(db, "SELECT a.airplane_id FROM airplane a WHERE a.layout_id = ? AND a.returned_on IS NULL"
                        " AND a.awaiting_delivery = 0"
                        " AND NOT EXISTS (SELECT 1 FROM journey x WHERE x.airplane_id = a.airplane_id)"
                        " AND NOT EXISTS (SELECT 1 FROM rotation_ship r WHERE r.airplane_id = a.airplane_id)"
                        " AND NOT EXISTS (SELECT 1 FROM planned_flight pf WHERE pf.airplane_id = a.airplane_id)"
                        " ORDER BY a.airplane_id LIMIT 2");
    q.bind(1, layoutId);
    std::vector<std::int64_t> ships;
    while (q.next()) ships.push_back(q.integer(0));
    if (ships.empty()) return fail("no idle ship of Demo Pacific's layout");
    const std::string since = formatInstant(now - std::chrono::hours(48));
    for (const std::int64_t ship : ships) {
        db::Statement move(db, "UPDATE airplane SET location_airport_id = ? WHERE airplane_id = ?");
        move.bind(1, start);
        move.bind(2, ship);
        if (!move.run()) return fail(move.error());
        if (!assignShip(db, journeyId, ship, since, error)) return false;
    }
    RotationEngine engine(db, catalog);
    return engine.advanceTo(now, rates, config, error).has_value();
}

}  // namespace blocktime
