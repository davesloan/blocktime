// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "rotation_store.h"

#include <algorithm>
#include <format>

#include "journey_store.h"
#include "local_time.h"
#include "ship_name.h"

namespace blocktime {

namespace {

bool fail(std::string* error, std::string message) {
    if (error) *error = std::move(message);
    return false;
}

struct ShipFacts {
    std::int64_t layoutId = 0;
    std::string icao;
    bool returned = false, awaitingDelivery = false, planned = false;
    std::optional<std::string> journeyName;
};

std::optional<ShipFacts> shipFacts(db::Database& db, std::int64_t airplaneId) {
    db::Statement q(db, "SELECT a.layout_id, p.icao_code, a.returned_on IS NOT NULL, a.awaiting_delivery,"
                        " EXISTS (SELECT 1 FROM planned_flight pf WHERE pf.airplane_id = a.airplane_id),"
                        " (SELECT j.name FROM journey j WHERE j.airplane_id = a.airplane_id)"
                        " FROM airplane a JOIN airport p ON p.airport_id = a.location_airport_id"
                        " WHERE a.airplane_id = ?");
    q.bind(1, airplaneId);
    if (!q.next()) return std::nullopt;
    ShipFacts s{q.integer(0), q.text(1), q.integer(2) != 0, q.integer(3) != 0, q.integer(4) != 0, std::nullopt};
    if (!q.isNull(5)) s.journeyName = q.text(5);
    return s;
}

std::int64_t layoutOf(db::Database& db, std::int64_t journeyId) {
    db::Statement q(db, "SELECT layout_id FROM journey WHERE journey_id = ?");
    q.bind(1, journeyId);
    return q.next() ? q.integer(0) : 0;
}

// The origins of the journey's legs that start a chain (not connecting): where a rotation ship may join or resume.
std::vector<std::string> joinAirports(const JourneyView& j) {
    std::vector<std::string> out;
    for (const JourneyLegView& l : j.legs) {
        if (!l.connecting && std::find(out.begin(), out.end(), l.originIcao) == out.end()) out.push_back(l.originIcao);
    }
    return out;
}

bool canJoinAt(const JourneyView& j, const std::string& icao) {
    const auto at = joinAirports(j);
    return std::find(at.begin(), at.end(), icao) != at.end();
}

int shipCount(db::Database& db, std::int64_t journeyId) {
    db::Statement q(db, "SELECT COUNT(*) FROM rotation_ship WHERE journey_id = ?");
    q.bind(1, journeyId);
    return q.next() ? static_cast<int>(q.integer(0)) : 0;
}

std::string journeyName(db::Database& db, std::int64_t journeyId) {
    db::Statement q(db, "SELECT name FROM journey WHERE journey_id = ?");
    q.bind(1, journeyId);
    return q.next() ? q.text(0) : std::string();
}

struct RotationRow {
    std::int64_t journeyId = 0;
    bool paused = false, removing = false;
};

std::optional<RotationRow> rotationRow(db::Database& db, std::int64_t airplaneId) {
    db::Statement q(db, "SELECT journey_id, paused, removing FROM rotation_ship WHERE airplane_id = ?");
    q.bind(1, airplaneId);
    if (!q.next()) return std::nullopt;
    return RotationRow{q.integer(0), q.integer(1) != 0, q.integer(2) != 0};
}

bool run(db::Statement& s, std::string* error) {
    if (s.run()) return true;
    return fail(error, "Couldn't save it: " + s.error());
}

}  // namespace

std::string possessive(std::string_view name) {
    return std::string(name) + (!name.empty() && (name.back() == 's' || name.back() == 'S') ? "'" : "'s");
}

std::optional<RotationView> loadRotation(db::Database& db, std::int64_t journeyId) {
    const auto j = loadJourney(db, journeyId);
    if (!j) return std::nullopt;
    RotationView r;
    r.journeyId = journeyId;
    r.name = j->name;
    r.complete = j->state == JourneyState::Complete;
    r.maxShips = static_cast<int>(j->legs.size()) - 1;
    db::Statement q(db, "SELECT j.belly_cargo, t.role FROM journey j JOIN layout l USING (layout_id)"
                        " JOIN aircraft_type t USING (aircraft_type_id) WHERE j.journey_id = ?");
    q.bind(1, journeyId);
    if (q.next()) {
        r.bellyCargo = q.integer(0) != 0;
        r.offersBellyCargo = q.text(1) == "airliner";
    }
    db::Statement s(db, "SELECT r.airplane_id, p.icao_code, r.paused, r.removing FROM rotation_ship r"
                        " JOIN airplane a USING (airplane_id) JOIN airport p ON p.airport_id = a.location_airport_id"
                        " WHERE r.journey_id = ? ORDER BY r.airplane_id");
    s.bind(1, journeyId);
    while (s.next()) {
        RotationShip ship{s.integer(0), shipLabel(s.integer(0)), s.text(1), RotationShipState::Active};
        if (s.integer(2) != 0) ship.state = RotationShipState::Paused;
        if (s.integer(3) != 0) ship.state = RotationShipState::Removing;
        r.ships.push_back(std::move(ship));
    }
    return r;
}

std::optional<std::int64_t> rotationOfAirplane(db::Database& db, std::int64_t airplaneId) {
    const auto row = rotationRow(db, airplaneId);
    if (!row) return std::nullopt;
    return row->journeyId;
}

std::vector<std::int64_t> shipsThatCanJoin(db::Database& db, std::int64_t journeyId) {
    std::vector<std::int64_t> out;
    const auto j = loadJourney(db, journeyId);
    if (!j || j->state != JourneyState::Complete) return out;
    if (shipCount(db, journeyId) >= static_cast<int>(j->legs.size()) - 1) return out;
    db::Statement q(db, "SELECT a.airplane_id, p.icao_code FROM airplane a"
                        " JOIN airport p ON p.airport_id = a.location_airport_id"
                        " WHERE a.layout_id = ? AND a.returned_on IS NULL AND a.awaiting_delivery = 0"
                        " AND NOT EXISTS (SELECT 1 FROM journey x WHERE x.airplane_id = a.airplane_id)"
                        " AND NOT EXISTS (SELECT 1 FROM rotation_ship r WHERE r.airplane_id = a.airplane_id)"
                        " AND NOT EXISTS (SELECT 1 FROM planned_flight pf WHERE pf.airplane_id = a.airplane_id)"
                        " ORDER BY a.airplane_id");
    q.bind(1, layoutOf(db, journeyId));
    while (q.next()) {
        if (canJoinAt(*j, q.text(1))) out.push_back(q.integer(0));
    }
    return out;
}

std::string onRotationRefusal(db::Database& db, std::int64_t airplaneId) {
    const auto row = rotationRow(db, airplaneId);
    if (!row) return "";
    return std::format("{} flies the rotation {}.", shipLabel(airplaneId), journeyName(db, row->journeyId));
}

bool assignShip(db::Database& db, std::int64_t journeyId, std::int64_t airplaneId, std::string_view now,
                std::string* error) {
    const auto j = loadJourney(db, journeyId);
    if (!j) return fail(error, "That journey isn't in the database.");
    if (j->state != JourneyState::Complete) {
        return fail(error, std::format("Fly every leg of {} before it can be a rotation.", j->name));
    }
    const int most = static_cast<int>(j->legs.size()) - 1;
    if (shipCount(db, journeyId) >= most) {
        return fail(error, std::format("{} has {} ships, its most (one fewer than its legs).", j->name, most));
    }
    const std::string label = shipLabel(airplaneId);
    const auto ship = shipFacts(db, airplaneId);
    if (!ship || ship->returned) return fail(error, label + " isn't in the fleet.");
    if (ship->awaitingDelivery) return fail(error, label + " hasn't been delivered yet.");
    if (ship->layoutId != layoutOf(db, journeyId)) {
        return fail(error, std::format("{} isn't a {}, the layout {} flies.", label, j->layoutName, j->name));
    }
    if (std::string why = onRotationRefusal(db, airplaneId); !why.empty()) return fail(error, why);
    if (ship->journeyName) return fail(error, std::format("{} is on the journey {}.", label, *ship->journeyName));
    if (ship->planned) return fail(error, label + " has a flight planned. Settle or cancel it first.");
    if (!canJoinAt(*j, ship->icao)) {
        return fail(error, std::format("{} is at {}: assign a ship parked where one of {} legs starts.", label,
                                       ship->icao, possessive(j->name)));
    }
    db::Statement insert(db, "INSERT INTO rotation_ship (airplane_id, journey_id, paused, removing, active_since)"
                             " VALUES (?, ?, 0, 0, ?)");
    insert.bind(1, airplaneId);
    insert.bind(2, journeyId);
    insert.bind(3, now);
    return run(insert, error);
}

bool pauseShip(db::Database& db, std::int64_t airplaneId, std::string* error) {
    const auto row = rotationRow(db, airplaneId);
    const std::string label = shipLabel(airplaneId);
    if (!row) return fail(error, label + " isn't on a rotation.");
    if (row->paused) return fail(error, label + " is already paused.");
    if (row->removing) return fail(error, label + " is leaving its rotation.");
    db::Statement u(db, "UPDATE rotation_ship SET paused = 1 WHERE airplane_id = ?");
    u.bind(1, airplaneId);
    return run(u, error);
}

bool resumeShip(db::Database& db, std::int64_t airplaneId, std::string_view now, std::string* error) {
    const auto row = rotationRow(db, airplaneId);
    const std::string label = shipLabel(airplaneId);
    if (!row) return fail(error, label + " isn't on a rotation.");
    if (!row->paused) return fail(error, label + " isn't paused.");
    const auto j = loadJourney(db, row->journeyId);
    const auto ship = shipFacts(db, airplaneId);
    if (!j || !ship) return fail(error, "That rotation isn't in the database.");
    if (ship->planned) return fail(error, label + " has a flight planned. Settle or cancel it first.");
    if (!canJoinAt(*j, ship->icao)) {
        return fail(error, std::format("{} is at {}: fly it to where one of {} legs starts first.", label, ship->icao,
                                       possessive(j->name)));
    }
    db::Statement u(db, "UPDATE rotation_ship SET paused = 0, active_since = ? WHERE airplane_id = ?");
    u.bind(1, now);
    u.bind(2, airplaneId);
    return run(u, error);
}

bool removeShip(db::Database& db, std::int64_t airplaneId, std::string* error) {
    const auto row = rotationRow(db, airplaneId);
    if (!row) return fail(error, shipLabel(airplaneId) + " isn't on a rotation.");
    db::Statement u(db, "UPDATE rotation_ship SET paused = 0, removing = 1 WHERE airplane_id = ?");
    u.bind(1, airplaneId);
    return run(u, error);
}

bool setBellyCargo(db::Database& db, std::int64_t journeyId, bool on, std::string* error) {
    db::Statement u(db, "UPDATE journey SET belly_cargo = ? WHERE journey_id = ?");
    u.bind(1, std::int64_t{on ? 1 : 0});
    u.bind(2, journeyId);
    return run(u, error);
}

std::string rotationFlyRefusal(db::Database& db, std::int64_t airplaneId) {
    const auto row = rotationRow(db, airplaneId);
    if (!row) return "";
    if (row->paused) {
        // Still in the air on its last leg: its settle will park it at that leg's end, so Dave waits for it (review).
        db::Statement q(db, "SELECT o.icao_code, a.icao_code, b.block_in_at FROM background_leg b"
                            " JOIN scheduled_leg s USING (scheduled_leg_id) JOIN ship_day d USING (ship_day_id)"
                            " JOIN journey_leg l USING (journey_leg_id) JOIN journey j ON j.journey_id = l.journey_id"
                            " JOIN airport a ON a.airport_id = l.destination_airport_id"
                            " JOIN airport o ON o.airport_id = COALESCE((SELECT p.destination_airport_id"
                            "  FROM journey_leg p WHERE p.journey_id = l.journey_id AND p.seq = l.seq - 1),"
                            "  j.start_airport_id)"
                            " WHERE d.airplane_id = ? AND NOT EXISTS (SELECT 1 FROM background_leg_settlement t"
                            "  WHERE t.scheduled_leg_id = b.scheduled_leg_id)");
        q.bind(1, airplaneId);
        if (!q.next()) return "";
        return std::format("{} is flying {}–{}: it parks at {}.", shipLabel(airplaneId), q.text(0), q.text(1),
                           localClock(q.text(2)));
    }
    return std::format("{} flies {}: pause it on the rotation's page to fly it yourself.", shipLabel(airplaneId),
                       journeyName(db, row->journeyId));
}

}  // namespace blocktime
