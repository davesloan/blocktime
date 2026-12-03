// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "live_track.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "geo.h"

namespace blocktime {

namespace {

constexpr double kMetresPerNm = 1852.0;
constexpr double kMinSpacingNm = 0.2;
constexpr double kPointsPerRoute = 600;
constexpr double kDefaultTopFt = 35000;

double nm(const RoutePoint& a, const RoutePoint& b) { return distanceMeters(a.lat, a.lon, b.lat, b.lon) / kMetresPerNm; }

// The point a fraction f of the way from a to b along their great circle.
RoutePoint between(const RoutePoint& a, const RoutePoint& b, double f) {
    constexpr double rad = std::numbers::pi / 180.0;
    const double la1 = a.lat * rad, lo1 = a.lon * rad, la2 = b.lat * rad, lo2 = b.lon * rad;
    const double x1 = std::cos(la1) * std::cos(lo1), y1 = std::cos(la1) * std::sin(lo1), z1 = std::sin(la1);
    const double x2 = std::cos(la2) * std::cos(lo2), y2 = std::cos(la2) * std::sin(lo2), z2 = std::sin(la2);
    const double d = std::acos(std::clamp(x1 * x2 + y1 * y2 + z1 * z2, -1.0, 1.0));
    if (d < 1e-12) return a;
    const double s = std::sin(d), wa = std::sin((1 - f) * d) / s, wb = std::sin(f * d) / s;
    const double x = wa * x1 + wb * x2, y = wa * y1 + wb * y2, z = wa * z1 + wb * z2;
    return {std::atan2(z, std::hypot(x, y)) / rad, std::atan2(y, x) / rad};
}

}  // namespace

double routeLengthNm(const std::vector<RoutePoint>& route) {
    double total = 0;
    for (std::size_t i = 1; i < route.size(); ++i) total += nm(route[i - 1], route[i]);
    return total;
}

std::vector<RoutePoint> routeDots(const std::vector<RoutePoint>& route, int count) {
    if (route.size() < 2) return route;
    const double total = routeLengthNm(route);
    const double spacing = total / std::max(1, count);
    std::vector<RoutePoint> out{route.front()};
    for (std::size_t i = 1; i < route.size(); ++i) {
        const double length = nm(route[i - 1], route[i]);
        const int segments = spacing > 0 ? std::max(1, static_cast<int>(std::lround(length / spacing))) : 1;
        for (int k = 1; k <= segments; ++k) {
            out.push_back(k == segments ? route[i] : between(route[i - 1], route[i], static_cast<double>(k) / segments));
        }
    }
    return out;
}

RoutePlace placeAtShare(const std::vector<RoutePoint>& route, double share) {
    if (route.empty()) return {};
    if (route.size() == 1) return {route[0].lat, route[0].lon, 0};
    const double target = std::clamp(share, 0.0, 1.0) * routeLengthNm(route);
    double walked = 0;
    for (std::size_t i = 1; i < route.size(); ++i) {
        const RoutePoint& a = route[i - 1];
        const RoutePoint& b = route[i];
        const double length = nm(a, b);
        if (walked + length >= target || i + 1 == route.size()) {
            const double f = length > 0 ? std::clamp((target - walked) / length, 0.0, 1.0) : 0.0;
            const RoutePoint p = f >= 1 ? b : between(a, b, f);
            // The course onwards to b; at b itself, the course arriving there (the reverse course from b, turned).
            const double bearing = f < 1 ? initialCourseDeg(p.lat, p.lon, b.lat, b.lon)
                                         : std::fmod(initialCourseDeg(b.lat, b.lon, a.lat, a.lon) + 180.0, 360.0);
            return {p.lat, p.lon, bearing};
        }
        walked += length;
    }
    return {route.back().lat, route.back().lon, 0};
}

void LiveTrack::reset(int cruiseFt, double routeNm) {
    topFt_ = cruiseFt > 0 ? cruiseFt : kDefaultTopFt;
    spacingNm_ = std::max(kMinSpacingNm, routeNm / kPointsPerRoute);
    runs_.clear();
}

bool LiveTrack::add(double lat, double lon, double altFt) {
    const TrackPoint point{lat, lon, std::max(0.0, altFt)};
    const AltitudeBand band = bandOf(point.altFt, topFt_);
    if (runs_.empty()) {
        runs_.push_back({band, {point}});
        return true;
    }
    TrackRun& last = runs_.back();
    const TrackPoint& previous = last.points.back();
    if (band != last.band) {
        runs_.push_back({band, {previous, point}});
        return true;
    }
    if (nm({previous.lat, previous.lon}, {lat, lon}) < spacingNm_) return false;
    last.points.push_back(point);
    return true;
}

}  // namespace blocktime
