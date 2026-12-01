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

#include "flight_events.h"
#include "flight_logs.h"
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

bool writeFlightTrack(db::Database& db, std::int64_t flightId, const FlownTrack& track, std::string* error) {
    const std::vector<TrackPoint> points = thinTrack(track.points);
    if (points.size() < 2) return true;
    const auto fail = [&](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    db::Statement row(db, "INSERT INTO flight_track (flight_id, distance_m, max_alt_ft) VALUES (?, ?, ?)");
    row.bind(1, flightId);
    row.bind(2, static_cast<std::int64_t>(std::llround(track.distanceM)));
    row.bind(3, static_cast<std::int64_t>(std::llround(track.maxAltFt)));
    if (!row.run()) return fail("flight_track: " + row.error());
    db::Statement point(db, "INSERT INTO flight_track_point (flight_id, seq, lat, lon, alt_ft) VALUES (?, ?, ?, ?, ?)");
    for (std::size_t i = 0; i < points.size(); ++i) {
        point.reset();
        point.bind(1, flightId);
        point.bind(2, static_cast<std::int64_t>(i));
        point.bind(3, points[i].lat);
        point.bind(4, points[i].lon);
        point.bind(5, static_cast<std::int64_t>(std::llround(points[i].altFt)));
        if (!point.run()) return fail("flight_track_point " + std::to_string(i) + ": " + point.error());
    }
    return true;
}

std::optional<StoredTrack> readFlightTrack(db::Database& db, std::string_view logFlightId) {
    db::Statement row(db, "SELECT t.flight_id, t.distance_m, t.max_alt_ft FROM flight_track t"
                          " JOIN flight f USING (flight_id) WHERE f.log_flight_id = ?");
    row.bind(1, logFlightId);
    if (!row.next()) return std::nullopt;
    StoredTrack t;
    const std::int64_t flightId = row.integer(0);
    t.distanceM = static_cast<double>(row.integer(1));
    t.maxAltFt = static_cast<double>(row.integer(2));
    db::Statement points(db, "SELECT lat, lon, alt_ft FROM flight_track_point WHERE flight_id = ? ORDER BY seq");
    points.bind(1, flightId);
    while (points.next()) {
        t.points.push_back({points.real(0), points.real(1), static_cast<double>(points.integer(2))});
    }
    return t;
}

int backfillFlightTracks(db::Database& db, const std::filesystem::path& eventsDir, std::string* error) {
    std::vector<std::pair<std::int64_t, std::string>> missing;
    {
        db::Statement q(db, "SELECT flight_id, log_flight_id FROM flight"
                            " WHERE flight_id NOT IN (SELECT flight_id FROM flight_track) ORDER BY flight_id");
        while (q.next()) missing.emplace_back(q.integer(0), q.text(1));
    }
    int filled = 0;
    for (const auto& [flightId, logFlightId] : missing) {
        const auto file = flightLogFor(eventsDir, logFlightId);
        if (!file) continue;
        const auto track = readFlownTrack(loadFlightLines(file->path, logFlightId), logFlightId);
        if (!track) continue;
        std::string message;
        db::Transaction tx(db);
        if (!tx.active()) {
            if (error) *error = tx.error();
            continue;
        }
        if (writeFlightTrack(db, flightId, *track, &message) && tx.commit(&message)) {
            ++filled;
        } else if (error) {
            *error = logFlightId + ": " + message;  // the transaction rolls back when tx goes
        }
    }
    return filled;
}

}  // namespace blocktime
