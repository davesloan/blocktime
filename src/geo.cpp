// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "geo.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blocktime {

double distanceMeters(double lat1Deg, double lon1Deg, double lat2Deg, double lon2Deg) {
    constexpr double kEarthRadiusM = 6371000.0;
    constexpr double kRad = std::numbers::pi / 180.0;
    const double dLat = (lat2Deg - lat1Deg) * kRad;
    const double dLon = (lon2Deg - lon1Deg) * kRad;
    const double a = std::sin(dLat / 2) * std::sin(dLat / 2) +
                     std::cos(lat1Deg * kRad) * std::cos(lat2Deg * kRad) * std::sin(dLon / 2) * std::sin(dLon / 2);
    return 2 * kEarthRadiusM * std::asin(std::sqrt(std::clamp(a, 0.0, 1.0)));
}

double initialCourseDeg(double lat1Deg, double lon1Deg, double lat2Deg, double lon2Deg) {
    constexpr double kRad = std::numbers::pi / 180.0;
    const double phi1 = lat1Deg * kRad, phi2 = lat2Deg * kRad, dLon = (lon2Deg - lon1Deg) * kRad;
    const double y = std::sin(dLon) * std::cos(phi2);
    const double x = std::cos(phi1) * std::sin(phi2) - std::sin(phi1) * std::cos(phi2) * std::cos(dLon);
    double course = std::atan2(y, x) / kRad;
    if (course < 0) course += 360;
    return course >= 360 ? 0 : course;
}

std::vector<LatLon> greatCirclePoints(double lat1Deg, double lon1Deg, double lat2Deg, double lon2Deg, int segments) {
    constexpr double kRad = std::numbers::pi / 180.0;
    segments = std::max(segments, 1);
    struct Vec {
        double x, y, z;
    };
    const auto unit = [&](double lat, double lon) {
        return Vec{std::cos(lat * kRad) * std::cos(lon * kRad), std::cos(lat * kRad) * std::sin(lon * kRad),
                   std::sin(lat * kRad)};
    };
    const Vec a = unit(lat1Deg, lon1Deg), b = unit(lat2Deg, lon2Deg);
    const double dot = a.x * b.x + a.y * b.y + a.z * b.z;
    const double cx = a.y * b.z - a.z * b.y, cy = a.z * b.x - a.x * b.z, cz = a.x * b.y - a.y * b.x;
    const double angle = std::atan2(std::sqrt(cx * cx + cy * cy + cz * cz), dot);
    std::vector<LatLon> points;
    points.reserve(static_cast<std::size_t>(segments) + 1);
    points.push_back({lat1Deg, std::remainder(lon1Deg, 360.0)});
    for (int i = 1; i < segments; ++i) {
        const double t = static_cast<double>(i) / segments;
        double wa = 1 - t, wb = t;  // nearly the same point: linear is as good
        if (std::sin(angle) > 1e-12) {
            wa = std::sin((1 - t) * angle) / std::sin(angle);
            wb = std::sin(t * angle) / std::sin(angle);
        }
        const double x = wa * a.x + wb * b.x, y = wa * a.y + wb * b.y, z = wa * a.z + wb * b.z;
        points.push_back({std::atan2(z, std::sqrt(x * x + y * y)) / kRad, std::atan2(y, x) / kRad});
    }
    points.push_back({lat2Deg, std::remainder(lon2Deg, 360.0)});
    return points;
}

}  // namespace blocktime
