// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "flight_milestones.h"

#include <format>
#include <map>
#include <optional>

#include "debrief_score.h"
#include "debrief_store.h"

namespace blocktime {

namespace {

bool countsAsMilestone(long long n) { return n == 1 || n == 5 || n == 10 || n == 25 || n == 50 || n % 100 == 0; }

std::string arrivalText(long long n, const std::string& icao) {
    if (n == 1) return "First arrival at " + icao;
    return std::format("{}th arrival at {}", n, icao);  // 5th, 10th, 25th, 50th, 100th, 200th...
}

}  // namespace

std::vector<std::string> flightMilestones(db::Database& db, std::string_view logFlightId) {
    std::vector<std::string> out;
    db::Statement self(db, "SELECT f.flight_id, f.block_in_at, f.arrival_airport_id, ap.icao_code, l.aircraft_type_id,"
                           " t.code FROM flight f JOIN airport ap ON ap.airport_id = f.arrival_airport_id"
                           " JOIN airplane a USING (airplane_id) JOIN layout l ON l.layout_id = a.layout_id"
                           " JOIN aircraft_type t ON t.aircraft_type_id = l.aircraft_type_id"
                           " WHERE f.log_flight_id = ?");
    self.bind(1, logFlightId);
    if (!self.next()) return out;
    const std::string blockIn = self.text(1);
    const std::int64_t arrivalId = self.integer(2), typeId = self.integer(4);
    const std::string icao = self.text(3), typeCode = self.text(5);

    // The arrival count at the airport landed at, this flight included.
    db::Statement arrivals(db, "SELECT COUNT(*) FROM flight WHERE arrival_airport_id = ?"
                               " AND unixepoch(block_in_at) <= unixepoch(?)");
    arrivals.bind(1, arrivalId);
    arrivals.bind(2, blockIn);
    if (arrivals.next() && countsAsMilestone(arrivals.integer(0))) out.push_back(arrivalText(arrivals.integer(0), icao));

    // The smoothest landing in the type: lower sink than every earlier landing in it.
    db::Statement smooth(db, "SELECT l.vs_fpm, (SELECT MIN(e.vs_fpm) FROM flight_landing e JOIN flight ef USING (flight_id)"
                             "  JOIN airplane ea ON ea.airplane_id = ef.airplane_id"
                             "  JOIN layout el ON el.layout_id = ea.layout_id"
                             "  WHERE el.aircraft_type_id = ? AND unixepoch(ef.block_in_at) < unixepoch(?))"
                             " FROM flight_landing l JOIN flight f USING (flight_id) WHERE f.log_flight_id = ?");
    smooth.bind(1, typeId);
    smooth.bind(2, blockIn);
    smooth.bind(3, logFlightId);
    if (smooth.next() && !smooth.isNull(1) && smooth.integer(0) < smooth.integer(1)) {
        out.push_back("Smoothest landing in the " + typeCode + " so far");
    }

    // The best score: above every earlier scored flight. Scores come from the rules every time (D-160).
    const auto measured = loadMeasurements(db);
    if (const auto it = measured.find(std::string(logFlightId)); it != measured.end()) {
        const int score = scoreFlight(it->second).score;
        db::Statement earlier(db, "SELECT log_flight_id FROM flight WHERE unixepoch(block_in_at) < unixepoch(?)");
        earlier.bind(1, blockIn);
        std::optional<int> best;
        while (earlier.next()) {
            const auto e = measured.find(earlier.text(0));
            if (e == measured.end()) continue;
            const int s = scoreFlight(e->second).score;
            if (!best || s > *best) best = s;
        }
        if (best && score > *best) out.push_back("Best score so far");
    }
    return out;
}

}  // namespace blocktime
