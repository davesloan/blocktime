// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "track_bands.h"

#include <algorithm>

namespace blocktime {

namespace {

AltitudeBand bandOf(double altFt, double highestFt) {
    if (highestFt <= 0) return AltitudeBand::Ground;
    const double share = altFt / highestFt;
    if (share < 0.10) return AltitudeBand::Ground;
    if (share < 0.40) return AltitudeBand::Low;
    if (share < 0.80) return AltitudeBand::Middle;
    return AltitudeBand::Cruise;
}

}  // namespace

std::vector<TrackRun> altitudeRuns(const std::vector<TrackPoint>& track) {
    double highest = 0;
    for (const TrackPoint& p : track) highest = std::max(highest, p.altFt);
    std::vector<TrackRun> runs;
    for (const TrackPoint& p : track) {
        const AltitudeBand band = bandOf(p.altFt, highest);
        if (runs.empty()) {
            runs.push_back({band, {p}});
        } else if (runs.back().band == band) {
            runs.back().points.push_back(p);
        } else if (runs.back().points.size() == 1) {  // a lone first point can't be drawn: it starts this run
            runs.back().band = band;
            runs.back().points.push_back(p);
        } else {
            const TrackPoint joint = runs.back().points.back();  // so the line has no gap
            runs.push_back({band, {joint, p}});
        }
    }
    return runs;
}

std::string_view bandName(AltitudeBand band) {
    switch (band) {
        case AltitudeBand::Ground: return "ground";
        case AltitudeBand::Low: return "low";
        case AltitudeBand::Middle: return "middle";
        case AltitudeBand::Cruise: return "cruise";
    }
    return "ground";
}

}  // namespace blocktime
