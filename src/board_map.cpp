// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "board_map.h"

#include <algorithm>

namespace blocktime {

PathPoint pointAlong(const std::vector<LatLon>& path, double share) {
    if (path.empty()) return {};
    if (path.size() == 1) return {path.front(), 0};
    std::vector<double> lengths;
    double total = 0;
    for (std::size_t i = 1; i < path.size(); ++i) {
        lengths.push_back(distanceMeters(path[i - 1].lat, path[i - 1].lon, path[i].lat, path[i].lon));
        total += lengths.back();
    }
    double left = std::clamp(share, 0.0, 1.0) * total;
    std::size_t i = 0;
    while (i + 1 < lengths.size() && left > lengths[i]) left -= lengths[i++];
    const LatLon& a = path[i];
    const LatLon& b = path[i + 1];
    const double f = lengths[i] > 0 ? std::clamp(left / lengths[i], 0.0, 1.0) : 0.0;
    double dLon = b.lon - a.lon;  // the short way across the date line
    if (dLon > 180) dLon -= 360;
    if (dLon < -180) dLon += 360;
    double lon = a.lon + dLon * f;
    if (lon > 180) lon -= 360;
    if (lon < -180) lon += 360;
    return {{a.lat + (b.lat - a.lat) * f, lon}, initialCourseDeg(a.lat, a.lon, b.lat, b.lon)};
}

std::vector<LatLon> legPath(db::Database& db, std::int64_t journeyFlightId, LatLon origin, LatLon destination) {
    std::vector<LatLon> path;
    db::Statement q(db, "SELECT lat, lon FROM flight_track_point WHERE flight_id = ? ORDER BY seq");
    q.bind(1, journeyFlightId);
    while (q.next()) path.push_back({q.real(0), q.real(1)});
    if (path.size() >= 2) return path;
    return greatCirclePoints(origin.lat, origin.lon, destination.lat, destination.lon, 64);
}

}  // namespace blocktime
