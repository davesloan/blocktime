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

}  // namespace blocktime
