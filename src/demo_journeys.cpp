// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "demo_journeys.h"

#include <chrono>
#include <format>
#include <optional>

#include "journey_store.h"

namespace blocktime {

namespace {

std::string instant(std::chrono::system_clock::time_point t) {
    return std::format("{:%Y-%m-%dT%H:%M:%SZ}", std::chrono::floor<std::chrono::seconds>(t));
}

// The journey, numbered from the first free hundred from 8000 (the copy's own journeys may hold some).
std::optional<std::int64_t> create(db::Database& db, NewJourney j, std::string* error) {
    for (int first = 8000; first <= 9000; first += 200) {
        j.firstFlightNumber = first;
        if (const auto id = createJourney(db, j, error)) return id;
    }
    return std::nullopt;
}

// A settled flight of the leg, as settling writes its main row (demo only: no cabins, phases or money). Its id.
std::optional<std::int64_t> insertFlight(db::Database& db, std::int64_t airplaneId, const JourneyLegView& leg,
                                         const std::string& blockOut, const std::string& blockIn, std::string* error) {
    db::Statement q(db, "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
                        " planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb,"
                        " planned_at, block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb)"
                        " SELECT ?, ?, ?, 'passenger', o.airport_id, d.airport_id, d.airport_id, 6000, 4100, ?, ?, ?, 0,"
                        " 20000, 9400 FROM airport o, airport d WHERE o.icao_code = ? AND d.icao_code = ?");
    q.bind(1, "demo-journey-" + leg.flightNumber);
    q.bind(2, airplaneId);
    q.bind(3, leg.flightNumber);
    q.bind(4, blockOut);
    q.bind(5, blockOut);
    q.bind(6, blockIn);
    q.bind(7, leg.originIcao);
    q.bind(8, leg.destinationIcao);
    if (!q.run()) {
        if (error) *error = q.error();
        return std::nullopt;
    }
    const std::int64_t id = db.lastInsertRowId();
    db::Statement link(db, "INSERT INTO journey_leg_flight (journey_leg_id, flight_id) VALUES (?, ?)");
    link.bind(1, leg.id);
    link.bind(2, id);
    if (!link.run()) {
        if (error) *error = link.error();
        return std::nullopt;
    }
    return id;
}

}  // namespace

bool seedDemoJourneys(db::Database& db, std::string* error) {
    const auto fail = [&](std::string message) {
        if (error) *error = std::move(message);
        return false;
    };
    db::Statement ship(db, "SELECT a.airplane_id, l.name, p.icao_code FROM airplane a"
                           " JOIN layout l ON l.layout_id = a.layout_id"
                           " JOIN airport p ON p.airport_id = a.location_airport_id"
                           " WHERE a.returned_on IS NULL AND a.awaiting_delivery = 0"
                           " AND NOT EXISTS (SELECT 1 FROM journey x WHERE x.airplane_id = a.airplane_id)"
                           " AND NOT EXISTS (SELECT 1 FROM planned_flight pf WHERE pf.airplane_id = a.airplane_id)"
                           " ORDER BY a.airplane_id LIMIT 1");
    if (!ship.next()) return fail("no delivered ship without a journey or a planned flight");
    const std::int64_t airplaneId = ship.integer(0);
    const std::string layout = ship.text(1), at = ship.text(2);
    if (at == "KBOS" || at == "BIKF" || at == "EIDW") return fail("the ship is parked on the demo loop, at " + at);

    const auto now = std::chrono::system_clock::now();
    NewJourney atlantic;
    atlantic.name = "Demo North Atlantic";
    atlantic.layoutName = layout;
    atlantic.startIcao = at;
    atlantic.legs = {{"KBOS", false}, {"BIKF", true}, {"EIDW", false}, {at, false}};
    atlantic.createdAt = instant(now - std::chrono::hours(48));
    const auto atlanticId = create(db, atlantic, error);
    if (!atlanticId) return false;
    if (!startJourney(db, *atlanticId, airplaneId, error)) return false;
    const auto journey = loadJourney(db, *atlanticId);
    if (!journey) return fail("the demo journey wasn't found");
    using std::chrono::hours;
    if (!insertFlight(db, airplaneId, journey->legs[0], instant(now - hours(30)), instant(now - hours(24)), error) ||
        !insertFlight(db, airplaneId, journey->legs[1], instant(now - hours(22)), instant(now - hours(18)), error)) {
        return false;
    }
    db::Statement move(db, "UPDATE airplane SET fuel_on_board_lb = 9400, location_airport_id = (SELECT airport_id FROM"
                           " airport WHERE icao_code = 'BIKF') WHERE airplane_id = ?");
    move.bind(1, airplaneId);
    if (!move.run()) return fail(move.error());

    NewJourney west;
    west.name = "Demo West";
    west.layoutName = layout;
    west.startIcao = "KSAN";
    west.legs = {{"KSLC", false}, {"KABQ", false}, {"KBFI", false}, {"KSAN", false}};
    west.createdAt = instant(now - hours(47));
    if (!create(db, west, error)) return false;

    // Paused: one leg flown, then the ship left it.
    NewJourney rockies;
    rockies.name = "Demo Rockies";
    rockies.layoutName = layout;
    rockies.startIcao = "KSLC";
    rockies.legs = {{"KABQ", false}, {"KSAN", false}, {"KBFI", false}, {"KSLC", false}};
    rockies.createdAt = instant(now - hours(120));
    const auto rockiesId = create(db, rockies, error);
    if (!rockiesId) return false;
    const auto paused = loadJourney(db, *rockiesId);
    if (!paused) return fail("the demo journey wasn't found");
    if (!insertFlight(db, airplaneId, paused->legs[0], instant(now - hours(100)), instant(now - hours(98)), error)) {
        return false;
    }

    // Complete: every leg flown, across the Pacific and back.
    NewJourney pacific;
    pacific.name = "Demo Pacific";
    pacific.layoutName = layout;
    pacific.startIcao = "KBFI";
    pacific.legs = {{"PANC", false}, {"RJTT", false}, {"PANC", false}, {"KBFI", false}};
    pacific.createdAt = instant(now - hours(240));
    const auto pacificId = create(db, pacific, error);
    if (!pacificId) return false;
    const auto complete = loadJourney(db, *pacificId);
    if (!complete) return fail("the demo journey wasn't found");
    for (std::size_t i = 0; i < complete->legs.size(); ++i) {
        const auto out = now - hours(230 - 20 * static_cast<int>(i));
        const auto in = out + std::chrono::minutes(static_cast<int>(complete->legs[i].distanceNm / 7.3) + 30);
        if (!insertFlight(db, airplaneId, complete->legs[i], instant(out), instant(in), error)) return false;
    }
    return true;
}

}  // namespace blocktime
