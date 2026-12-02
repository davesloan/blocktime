// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Small geometry helpers on the WGS-84 sphere approximation.

#pragma once

#include <vector>

namespace blocktime {

// Great-circle distance in metres between two lat/lon points (haversine, Earth radius 6,371,000 m).
double distanceMeters(double lat1Deg, double lon1Deg, double lat2Deg, double lon2Deg);

// The initial great-circle course from point 1 to point 2, true, in [0, 360) (D-307).
double initialCourseDeg(double lat1Deg, double lon1Deg, double lat2Deg, double lon2Deg);

struct LatLon {
    double lat = 0, lon = 0;
};

// Points along the great circle from 1 to 2, both ends included: `segments` + 1 points (segments >= 1), by spherical
// interpolation. Longitudes in [-180, 180] (D-317: the journey maps).
std::vector<LatLon> greatCirclePoints(double lat1Deg, double lon1Deg, double lat2Deg, double lon2Deg, int segments);

}  // namespace blocktime
