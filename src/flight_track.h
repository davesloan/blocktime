// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A settled flight's track (D-300, D-301): its positions read from its log lines, thinned by shape (Douglas–Peucker)
// for the maps. The log stays the full record (D-008); the thinned track is what the database keeps.

#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <optional>
#include <string_view>
#include <vector>

#include "log_line.h"
#include "sqlite_db.h"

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

// The flight's flight_track row and its thinned points (migration 17), inside the caller's transaction. A track with
// fewer than two points can't be drawn and isn't stored (returns true, writes nothing).
bool writeFlightTrack(db::Database& db, std::int64_t flightId, const FlownTrack& track, std::string* error);

struct StoredTrack {
    std::vector<TrackPoint> points;  // thinned, in flown order
    double distanceM = 0;
    double maxAltFt = 0;
};

// The stored track of the flight with this log flight id; nullopt when it has none.
std::optional<StoredTrack> readFlightTrack(db::Database& db, std::string_view logFlightId);

// Gives every settled flight without a flight_track row one from its log in eventsDir (flights settled before 0.24.0),
// one transaction per flight. A flight whose log isn't found is skipped. Returns how many got a track; `error` holds
// the last failure, if any (that flight is left without a track and tried again next time).
int backfillFlightTracks(db::Database& db, const std::filesystem::path& eventsDir, std::string* error);

}  // namespace blocktime
