// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The live map's data (docs/dashboard-redesign.md, milestone 20, D-324): the planned route's length, dots and places
// along its great circles, and the track flown so far in altitude bands against the plan's cruise. The track is thinned
// as it grows, so the map redraws its lines only now and then. Pure logic.

#pragma once

#include <vector>

#include "simbrief.h"
#include "track_bands.h"

namespace blocktime {

// The route's length in nm along its great circles; 0 with fewer than two points.
double routeLengthNm(const std::vector<RoutePoint>& route);

// Dots every routeLengthNm / count along the route, the ends included, at least 2 per segment.
std::vector<RoutePoint> routeDots(const std::vector<RoutePoint>& route, int count = 150);

struct RoutePlace {
    double lat = 0, lon = 0, bearingDeg = 0;  // the route's true course there, 0..360
};

// The point at `share` (0..1, clamped) of the route's length, with the route's bearing there. A route of fewer than
// two points gives its one point (or 0, 0).
RoutePlace placeAtShare(const std::vector<RoutePoint>& route, double share);

class LiveTrack {
public:
    // A new flight: the band top is cruiseFt (35,000 when 0 or less); spacing max(0.2 nm, routeNm / 600).
    void reset(int cruiseFt, double routeNm);
    // Keeps the point when it's the spacing or more from the last kept one, or its band differs; the first is always
    // kept. Returns true when kept. Negative altitudes count as the ground.
    bool add(double lat, double lon, double altFt);
    // Each run after the first starts with the last point of the one before.
    const std::vector<TrackRun>& runs() const { return runs_; }

private:
    double topFt_ = 35000, spacingNm_ = 0.2;
    std::vector<TrackRun> runs_;
};

}  // namespace blocktime
