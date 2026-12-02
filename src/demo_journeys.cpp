// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "demo_journeys.h"

#include <chrono>
#include <format>
#include <optional>

#include "flight_settlement.h"
#include "journey_store.h"
#include "loads.h"
#include "planned_flight.h"
#include "pricing.h"
#include "rates.h"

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

using Clock = std::chrono::system_clock;

bool run(db::Statement& q, std::string* error) {
    if (q.run()) return true;
    if (error) *error = q.error();
    return false;
}

// A made-up settled flight of the leg (demo only), as settling writes it: the row at full load with its cabins, the
// phases from taxi out to arrived, the GSX services before block out (catering left out with `noCatering`) and the
// deboarding after block in, and the money priced at full load with the fuel added and posted at block in. Its id.
std::optional<std::int64_t> insertFlight(db::Database& db, std::int64_t airplaneId, const JourneyLegView& leg,
                                         Clock::time_point out, Clock::time_point in, std::string* error,
                                         bool noCatering = false) {
    using std::chrono::minutes;
    const auto airplane = loadFlightAirplane(db, airplaneId);
    const LoadRoll loads = airplane ? fullLoads(airplane->cabins, airplane->holds, airplane->limits,
                                                FlightKind::Passenger)
                                    : LoadRoll{};
    const int fuelOut = 20000, fuelIn = 9400, fuelAdded = fuelOut - 9400;
    db::Statement q(db, "INSERT INTO flight (log_flight_id, airplane_id, flight_number, kind, origin_airport_id,"
                        " planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb,"
                        " planned_at, block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb)"
                        " SELECT ?, ?, ?, 'passenger', o.airport_id, d.airport_id, d.airport_id, ?, 4100, ?, ?, ?, ?,"
                        " ?, ? FROM airport o, airport d WHERE o.icao_code = ? AND d.icao_code = ?");
    q.bind(1, "demo-journey-" + leg.flightNumber);
    q.bind(2, airplaneId);
    q.bind(3, leg.flightNumber);
    q.bind(4, static_cast<std::int64_t>(loads.cargoLb));
    q.bind(5, instant(out - minutes(90)));
    q.bind(6, instant(out));
    q.bind(7, instant(in));
    q.bind(8, static_cast<std::int64_t>(fuelIn));
    q.bind(9, static_cast<std::int64_t>(fuelOut));
    q.bind(10, static_cast<std::int64_t>(fuelIn));
    q.bind(11, leg.originIcao);
    q.bind(12, leg.destinationIcao);
    if (!run(q, error)) return std::nullopt;
    const std::int64_t id = db.lastInsertRowId();
    db::Statement link(db, "INSERT INTO journey_leg_flight (journey_leg_id, flight_id) VALUES (?, ?)");
    link.bind(1, leg.id);
    link.bind(2, id);
    if (!run(link, error)) return std::nullopt;

    db::Statement cabin(db, "INSERT INTO flight_cabin (flight_id, cabin_class, passengers) VALUES (?, ?, ?)");
    for (const CabinLoad& c : loads.cabins) {
        cabin.reset();
        cabin.bind(1, id);
        cabin.bind(2, c.cabinClass);
        cabin.bind(3, static_cast<std::int64_t>(c.passengers));
        if (!run(cabin, error)) return std::nullopt;
    }

    const struct {
        const char* phase;
        Clock::time_point at;
    } phases[] = {{"taxi_out", out + minutes(4)}, {"takeoff", out + minutes(18)}, {"landing", in - minutes(14)},
                  {"taxi_in", in - minutes(13)}, {"arrived", in}};
    db::Statement phase(db, "INSERT INTO flight_phase (flight_id, seq, phase, started_at) VALUES (?, ?, ?, ?)");
    int seq = 0;
    for (const auto& p : phases) {
        phase.reset();
        phase.bind(1, id);
        phase.bind(2, static_cast<std::int64_t>(seq++));
        phase.bind(3, p.phase);
        phase.bind(4, instant(p.at));
        if (!run(phase, error)) return std::nullopt;
    }

    const struct {
        const char* service;
        Clock::time_point from, to;
    } services[] = {{"catering", out - minutes(50), out - minutes(31)},
                    {"refuelling", out - minutes(45), out - minutes(24)},
                    {"boarding", out - minutes(35), out - minutes(8)},
                    {"deboarding", in + minutes(3), in + minutes(17)}};
    db::Statement service(db, "INSERT INTO flight_service (flight_id, service, started_at, ended_at)"
                              " VALUES (?, ?, ?, ?)");
    for (const auto& sv : services) {
        if (noCatering && std::string_view(sv.service) == "catering") continue;
        service.reset();
        service.bind(1, id);
        service.bind(2, sv.service);
        service.bind(3, instant(sv.from));
        service.bind(4, instant(sv.to));
        if (!run(service, error)) return std::nullopt;
    }

    if (airplane) {
        PriceInput price;
        price.kind = FlightKind::Passenger;
        price.family = airplane->family;
        price.role = airplane->role;
        for (const Cabin& c : airplane->cabins) price.seatsInstalled += c.seats;
        price.cabins = loads.cabins;
        price.cargoLb = loads.cargoLb;
        price.distanceNm = leg.distanceNm;
        price.cruiseSpeedKt = airplane->cruiseSpeedKt;
        price.actualBlockHours = std::chrono::duration<double, std::ratio<3600>>(in - out).count();
        price.mlwLb = airplane->limits.mlwLb;
        price.fuelAddedLb = fuelAdded;
        price.fuelPriceCentsPer100Lb = Rates{}.fuelPer100Lb;
        price.leaseCentsPerHour = airplane->hourlyLeaseCents;
        if (!postFlightLines(db, id, instant(in), pricePreview(price, Rates{}), error)) return std::nullopt;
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
                           // A ship whose layout has a SimBrief profile first, so its legs have money (D-314).
                           " ORDER BY EXISTS (SELECT 1 FROM simbrief_profile sp WHERE sp.layout_id = a.layout_id) DESC,"
                           " a.airplane_id LIMIT 1");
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
    // Leg 2's catering wasn't recorded, so the page shows it ESTIMATED.
    if (!insertFlight(db, airplaneId, journey->legs[0], now - hours(30), now - hours(24), error) ||
        !insertFlight(db, airplaneId, journey->legs[1], now - hours(22), now - hours(18), error, true)) {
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
    if (!insertFlight(db, airplaneId, paused->legs[0], now - hours(100), now - hours(98), error)) {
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
        if (!insertFlight(db, airplaneId, complete->legs[i], out, in, error)) return false;
    }
    return true;
}

}  // namespace blocktime
