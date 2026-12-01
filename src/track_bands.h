// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The summary map's track in altitude colours (D-235, D-263): the track split into runs by its share of the flight's
// highest altitude, so a short hop still reaches the cruise colour at its top. Pure logic.

#pragma once

#include <string_view>
#include <vector>

#include "flight_track.h"

namespace blocktime {

enum class AltitudeBand { Ground, Low, Middle, Cruise };  // below 10%, 40%, 80% of the highest, then the rest

struct TrackRun {
    AltitudeBand band = AltitudeBand::Ground;
    std::vector<TrackPoint> points;  // each run after the first starts with the previous run's last point
};

// The band of an altitude, as a share of the track's highest point (Ground when that is 0 or below).
AltitudeBand bandOf(double altFt, double highestFt);

std::vector<TrackRun> altitudeRuns(const std::vector<TrackPoint>& track);
std::string_view bandName(AltitudeBand band);  // "ground", "low", "middle", "cruise"

}  // namespace blocktime
