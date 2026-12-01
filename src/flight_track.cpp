// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "flight_track.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "geo.h"
#include "track_bands.h"

namespace blocktime {

namespace {

constexpr double kEarthM = 6371000.0;
constexpr double kRadPerDeg = std::numbers::pi / 180.0;

std::optional<TrackPoint> position(const nlohmann::json& data) {
    const auto lat = data.find("lat");
    const auto lon = data.find("lon");
    if (lat == data.end() || lon == data.end() || !lat->is_number() || !lon->is_number()) return std::nullopt;
    const auto alt = data.find("alt_ft");
    return TrackPoint{lat->get<double>(), lon->get<double>(),
                      alt != data.end() && alt->is_number() ? alt->get<double>() : 0.0};
}

bool hasFlightId(const nlohmann::json& data, std::string_view id) {
    const auto it = data.find("flight_id");
    return it != data.end() && it->is_string() && it->get<std::string>() == id;
}

// The distance in metres from p to the chord a–b, in a flat projection centred on the chord.
double deviationM(const TrackPoint& p, const TrackPoint& a, const TrackPoint& b) {
    const double kx = std::cos((a.lat + b.lat) / 2 * kRadPerDeg) * kRadPerDeg * kEarthM;
    const double ky = kRadPerDeg * kEarthM;
    const double bx = (b.lon - a.lon) * kx, by = (b.lat - a.lat) * ky;
    const double px = (p.lon - a.lon) * kx, py = (p.lat - a.lat) * ky;
    const double len2 = bx * bx + by * by;
    const double t = len2 == 0 ? 0 : std::clamp((px * bx + py * by) / len2, 0.0, 1.0);
    return std::hypot(px - t * bx, py - t * by);
}

// Marks in `keep` the points between anchors a and b that Douglas–Peucker keeps. A stack, not recursion: a long-haul
// flight has tens of thousands of points.
void simplify(const std::vector<TrackPoint>& p, std::size_t a, std::size_t b, double tol, std::vector<char>& keep) {
    std::vector<std::pair<std::size_t, std::size_t>> stack{{a, b}};
    while (!stack.empty()) {
        const auto [from, to] = stack.back();
        stack.pop_back();
        double worst = 0;
        std::size_t at = from;
        for (std::size_t i = from + 1; i < to; ++i) {
            const double d = deviationM(p[i], p[from], p[to]);
            if (d > worst) {
                worst = d;
                at = i;
            }
        }
        if (worst > tol) {
            keep[at] = 1;
            stack.push_back({from, at});
            stack.push_back({at, to});
        }
    }
}

}  // namespace

std::optional<FlownTrack> readFlownTrack(const std::vector<LogLine>& lines, std::string_view logFlightId) {
    std::optional<FlownTrack> track;
    const auto add = [&](TrackPoint p) {
        if (!track->points.empty()) {
            const TrackPoint& last = track->points.back();
            track->distanceM += distanceMeters(last.lat, last.lon, p.lat, p.lon);
        }
        track->points.push_back(p);
    };
    for (const LogLine& l : lines) {
        if (!track) {
            if (l.type != "block_out" || !hasFlightId(l.data, logFlightId)) continue;
            track.emplace();
            if (auto p = position(l.data)) add({p->lat, p->lon, 0});
        } else if (l.type == "telemetry") {
            if (auto p = position(l.data)) {
                track->maxAltFt = std::max(track->maxAltFt, p->altFt);
                add(*p);
            }
        } else if (l.type == "block_in" && hasFlightId(l.data, logFlightId)) {
            if (auto p = position(l.data)) add({p->lat, p->lon, 0});
            break;
        }
    }
    return track;
}

std::vector<TrackPoint> thinTrack(const std::vector<TrackPoint>& points, double toleranceM, std::size_t maxPoints) {
    if (points.size() <= 2) return points;
    const std::size_t n = points.size();

    std::vector<char> anchor(n, 0);
    anchor.front() = anchor.back() = 1;
    std::size_t highest = 0;
    for (std::size_t i = 1; i < n; ++i) {
        if (points[i].altFt > points[highest].altFt) highest = i;
    }
    anchor[highest] = 1;
    const double maxAlt = points[highest].altFt;
    for (std::size_t i = 1; i < n; ++i) {
        if (bandOf(points[i].altFt, maxAlt) != bandOf(points[i - 1].altFt, maxAlt)) anchor[i - 1] = anchor[i] = 1;
    }

    for (double tol = toleranceM;; tol *= 2) {
        std::vector<char> keep = anchor;
        for (std::size_t a = 0; a + 1 < n;) {
            std::size_t b = a + 1;
            while (!anchor[b]) ++b;
            simplify(points, a, b, tol, keep);
            a = b;
        }
        std::vector<TrackPoint> out;
        for (std::size_t i = 0; i < n; ++i) {
            if (keep[i]) out.push_back(points[i]);
        }
        // The anchors alone may exceed the cap (a track that crosses band lines thousands of times): stop once
        // doubling no longer helps rather than loop forever.
        if (out.size() <= maxPoints || tol > 1e7) return out;
    }
}

}  // namespace blocktime
