// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A settled flight's track (D-300, D-301): its positions read from its log lines, thinned by shape (Douglas–Peucker)
// for the maps. The log stays the full record (D-008); the thinned track is what the database keeps.

#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include "log_line.h"

namespace blocktime {

struct TrackPoint {
    double lat = 0;
    double lon = 0;
    double altFt = 0;  // alt_ft (PLANE ALTITUDE); 0 for the block out and block in points
};

struct FlownTrack {
    std::vector<TrackPoint> points;  // the block_out position, every telemetry position, the block_in position
    double distanceM = 0;            // summed over every point, before thinning
    double maxAltFt = 0;             // telemetry only
};

inline constexpr double kTrackToleranceM = 10.0;
inline constexpr std::size_t kMaxTrackPoints = 2000;

// The positions from this flight's block_out (the one with its flight_id) to its block_in, or to the end of the lines
// when it has none. nullopt without that block_out.
std::optional<FlownTrack> readFlownTrack(const std::vector<LogLine>& lines, std::string_view logFlightId);

// Douglas–Peucker on lat/lon: a point stays when dropping it would move the line more than toleranceM. The ends, the
// highest point and both points on either side of every altitude-band change (track_bands) always stay, so the map's
// colours change where they did. Over maxPoints, the tolerance doubles until it fits.
std::vector<TrackPoint> thinTrack(const std::vector<TrackPoint>& points, double toleranceM = kTrackToleranceM,
                                  std::size_t maxPoints = kMaxTrackPoints);

}  // namespace blocktime
