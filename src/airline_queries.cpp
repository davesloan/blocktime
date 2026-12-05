// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "airline_queries.h"

#include "geo.h"
#include "ship_name.h"

namespace blocktime {

std::vector<AirplaneView> listAirplanes(db::Database& db) {
    std::vector<AirplaneView> out;
    db::Statement q(db,
                    "SELECT t.code, l.name, p.icao_code,"
                    " a.fuel_on_board_lb, a.awaiting_delivery, a.returned_on, COALESCE(a.return_reason, ''),"
                    " (SELECT COUNT(*) FROM flight WHERE airplane_id = a.airplane_id),"
                    " (SELECT COALESCE(SUM(unixepoch(block_in_at) - unixepoch(block_out_at)), 0) FROM flight"
                    "  WHERE airplane_id = a.airplane_id), a.airplane_id, a.hourly_lease_cents,"
                    " EXISTS (SELECT 1 FROM simbrief_profile WHERE layout_id = a.layout_id)"
                    " FROM airplane a JOIN layout l USING (layout_id) JOIN aircraft_type t USING (aircraft_type_id)"
                    " JOIN airport p ON p.airport_id = a.location_airport_id ORDER BY a.airplane_id");
    while (q.next()) {
        AirplaneView a;
        a.typeCode = q.text(0);
        a.layoutName = q.text(1);
        a.locationIcao = q.text(2);
        a.fuelOnBoardLb = static_cast<int>(q.integer(3));
        a.awaitingDelivery = q.integer(4) != 0;
        if (!q.isNull(5)) a.returnedOn = parseDate(q.text(5));
        a.returnReason = q.text(6);
        a.flights = static_cast<int>(q.integer(7));
        a.blockHours = static_cast<double>(q.integer(8)) / 3600.0;
        a.airplaneId = q.integer(9);
        a.hourlyLeaseCents = q.integer(10);
        a.hasProfile = q.integer(11) != 0;
        out.push_back(std::move(a));
    }
    return out;
}

std::vector<LedgerView> listLedger(db::Database& db) {
    std::vector<LedgerView> out;
    db::Statement q(db,
                    "SELECT l.posted_at, l.amount_cents, c.label, f.airplane_id, o.icao_code, d.icao_code"
                    " FROM ledger_line l JOIN ledger_category c ON c.code = l.category"
                    " LEFT JOIN flight_money_line fm ON fm.ledger_line_id = l.ledger_line_id"
                    " LEFT JOIN flight f ON f.flight_id = fm.flight_id"
                    " LEFT JOIN airport o ON o.airport_id = f.origin_airport_id"
                    " LEFT JOIN airport d ON d.airport_id = f.arrival_airport_id"
                    " ORDER BY l.posted_at DESC, l.ledger_line_id DESC");
    while (q.next()) {
        // Every line is a flight's since the reset (D-288): "Ship 1 KBFI–KSAN · Lease".
        LedgerView line{q.text(0), q.text(2), q.integer(1)};
        if (!q.isNull(3)) line.text = shipLabel(q.integer(3)) + " " + q.text(4) + "\u2013" + q.text(5) + " \u00b7 " + line.text;
        out.push_back(std::move(line));
    }
    return out;
}

Cents cashCents(db::Database& db) {
    db::Statement q(db, "SELECT COALESCE(SUM(amount_cents), 0) FROM ledger_line");
    return q.next() ? q.integer(0) : 0;
}

std::optional<Cents> cashCentsAsOf(db::Database& db, std::string_view instant) {
    db::Statement q(db, "SELECT COALESCE(SUM(amount_cents), 0) FROM ledger_line WHERE posted_at <= ?");
    q.bind(1, instant);
    if (!q.next()) return std::nullopt;
    return q.integer(0);
}

std::optional<double> airportDistanceNm(db::Database& db, std::string_view fromIcao, std::string_view toIcao) {
    db::Statement q(db, "SELECT a.latitude, a.longitude, b.latitude, b.longitude FROM airport a, airport b"
                        " WHERE a.icao_code = ? AND b.icao_code = ?");
    q.bind(1, fromIcao);
    q.bind(2, toIcao);
    if (!q.next()) return std::nullopt;
    constexpr double kMetresPerNm = 1852.0;
    return distanceMeters(q.real(0), q.real(1), q.real(2), q.real(3)) / kMetresPerNm;
}

std::optional<NearestAirport> nearestAirport(db::Database& db, double lat, double lon) {
    // A few thousand airports: scanning them all is quicker than being clever, and it's done once per flight.
    db::Statement q(db, "SELECT airport_id, icao_code, name, latitude, longitude FROM airport");
    std::optional<NearestAirport> best;
    while (q.next()) {
        const double d = distanceMeters(lat, lon, q.real(3), q.real(4));
        if (!best || d < best->distanceM) best = NearestAirport{q.integer(0), q.text(1), q.text(2), d};
    }
    return best;
}

std::set<std::string> settledLogFlightIds(db::Database& db) {
    std::set<std::string> ids;
    db::Statement q(db, "SELECT log_flight_id FROM flight");
    while (q.next()) ids.insert(q.text(0));
    return ids;
}

std::optional<double> hoursFlown(db::Database& db) {
    db::Statement q(db, "SELECT COALESCE(SUM(unixepoch(block_in_at) - unixepoch(block_out_at)), 0) FROM flight");
    if (!q.next()) return std::nullopt;
    return static_cast<double>(q.integer(0)) / 3600.0;
}

std::optional<double> hoursFlownAsOf(db::Database& db, std::string_view logFlightId) {
    db::Statement q(db, "SELECT COALESCE(SUM(unixepoch(f.block_in_at) - unixepoch(f.block_out_at)), 0), COUNT(t.flight_id)"
                        " FROM flight t LEFT JOIN flight f ON unixepoch(f.block_in_at) <= unixepoch(t.block_in_at)"
                        " WHERE t.log_flight_id = ?");
    q.bind(1, logFlightId);
    if (!q.next() || q.integer(1) == 0) return std::nullopt;
    return static_cast<double>(q.integer(0)) / 3600.0;
}

std::optional<double> hoursFlownBefore(db::Database& db, std::string_view instant) {
    db::Statement q(db, "SELECT COALESCE(SUM(unixepoch(block_in_at) - unixepoch(block_out_at)), 0) FROM flight"
                        " WHERE unixepoch(block_in_at) < unixepoch(?)");
    q.bind(1, instant);
    if (!q.next()) return std::nullopt;
    return static_cast<double>(q.integer(0)) / 3600.0;
}

Cents cashAfterFlight(db::Database& db, std::string_view logFlightId) {
    db::Statement q(db, "SELECT COALESCE(SUM(amount_cents), 0) FROM ledger_line WHERE ledger_line_id <="
                        " (SELECT MAX(m.ledger_line_id) FROM flight_money_line m JOIN flight f USING (flight_id)"
                        "  WHERE f.log_flight_id = ?)");
    q.bind(1, logFlightId);
    return q.next() ? q.integer(0) : 0;
}

namespace {

// Settled flights as the screens read them, newest block in first. `where` filters them ("" for all), with
// `logFlightId` bound to its one parameter when it has one.
std::vector<FlightView> readFlights(db::Database& db, std::string_view where, std::string_view logFlightId) {
    std::vector<FlightView> out;
    db::Statement q(db,
                    "SELECT f.flight_id, f.log_flight_id, f.flight_number, l.name, t.code, f.kind,"
                    " o.icao_code, d.icao_code, r.icao_code, o.latitude, o.longitude, r.latitude, r.longitude,"
                    " f.block_out_at, f.block_in_at, unixepoch(f.block_in_at) - unixepoch(f.block_out_at),"
                    " f.fuel_out_lb, f.fuel_in_lb, COALESCE(f.arrival_parking, ''), tr.distance_m, tr.max_alt_ft,"
                    " f.airplane_id, COALESCE(f.origin_parking, '')"
                    " FROM flight f JOIN airplane a USING (airplane_id) JOIN layout l ON l.layout_id = a.layout_id"
                    " JOIN aircraft_type t USING (aircraft_type_id)"
                    " LEFT JOIN flight_track tr ON tr.flight_id = f.flight_id"
                    " JOIN airport o ON o.airport_id = f.origin_airport_id"
                    " JOIN airport d ON d.airport_id = f.planned_destination_airport_id"
                    " JOIN airport r ON r.airport_id = f.arrival_airport_id" +
                        std::string(where) + " ORDER BY f.block_in_at DESC, f.flight_id DESC");
    if (!where.empty()) q.bind(1, std::string(logFlightId));
    db::Statement lines(db, "SELECT l.category, c.label, l.amount_cents FROM flight_money_line m"
                            " JOIN ledger_line l USING (ledger_line_id) JOIN ledger_category c ON c.code = l.category"
                            " WHERE m.flight_id = ? ORDER BY l.ledger_line_id");
    while (q.next()) {
        FlightView f;
        f.logFlightId = q.text(1);
        f.flightNumber = q.text(2);
        f.layoutName = q.text(3);
        f.airplaneId = q.integer(21);
        f.typeCode = q.text(4);
        f.kind = q.text(5);
        f.origin = q.text(6);
        f.plannedDestination = q.text(7);
        f.arrival = q.text(8);
        f.originLat = q.real(9);
        f.originLon = q.real(10);
        f.arrivalLat = q.real(11);
        f.arrivalLon = q.real(12);
        f.blockOutAt = q.text(13);
        f.blockInAt = q.text(14);
        f.blockS = q.integer(15);
        f.fuelOutLb = static_cast<int>(q.integer(16));
        f.fuelInLb = static_cast<int>(q.integer(17));
        f.arrivalParking = q.text(18);
        f.originParking = q.text(22);
        if (!q.isNull(19)) {
            f.distanceNm = static_cast<double>(q.integer(19)) / 1852.0;
            f.maxAltFt = static_cast<double>(q.integer(20));
        }
        lines.reset();
        lines.bind(1, q.integer(0));
        while (lines.next()) {
            MoneyLine m{lines.text(0), lines.text(1), lines.integer(2)};
            (m.cents > 0 ? f.income : f.costs).push_back(m);
            f.totalCents += m.cents;
        }
        out.push_back(std::move(f));
    }
    return out;
}

}  // namespace

std::vector<FlightView> listFlights(db::Database& db) { return readFlights(db, "", ""); }

std::optional<FlightView> flightByLogId(db::Database& db, std::string_view logFlightId) {
    auto flights = readFlights(db, " WHERE f.log_flight_id = ?", logFlightId);
    if (flights.empty()) return std::nullopt;
    return std::move(flights.front());
}

int airportCount(db::Database& db) {
    db::Statement q(db, "SELECT COUNT(*) FROM airport");
    return q.next() ? static_cast<int>(q.integer(0)) : 0;
}

}  // namespace blocktime

namespace blocktime {

std::optional<AirplaneLimits> airplaneLimits(db::Database& db, std::int64_t airplaneId) {
    db::Statement q(db,
                    "SELECT p.min_runway_ft, p.mlw_lb, p.passenger_weight_lb, p.bag_weight_lb,"
                    " p.mzfw_lb - p.empty_weight_lb FROM simbrief_profile p JOIN airplane a USING (layout_id)"
                    " WHERE a.airplane_id = ?");
    q.bind(1, airplaneId);
    if (!q.next()) return std::nullopt;
    return AirplaneLimits{static_cast<int>(q.integer(0)), static_cast<int>(q.integer(1)),
                          static_cast<int>(q.integer(2)), static_cast<int>(q.integer(3)),
                          static_cast<int>(q.integer(4))};
}

}  // namespace blocktime
