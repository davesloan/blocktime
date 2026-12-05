// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where a Flight Board plane sits (docs/rotations.md "The Flight Board", D-340 call 3): a point a share of the way
// along a path, by distance, and the path of a leg, the journey flight's stored track or the great circle.

#pragma once

#include <cstdint>
#include <vector>

#include "geo.h"
#include "sqlite_db.h"

namespace blocktime {

struct PathPoint {
    LatLon at;
    double headingDeg = 0;
};

// The point at `share` (0..1, clamped) of the path's length, heading along the path there. Needs >= 2 points.
PathPoint pointAlong(const std::vector<LatLon>& path, double share);

// The journey flight's stored track (flight_track_point by seq), or a 64-segment great circle between the airports
// when it has none.
std::vector<LatLon> legPath(db::Database& db, std::int64_t journeyFlightId, LatLon origin, LatLon destination);

}  // namespace blocktime
