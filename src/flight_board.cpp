// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "flight_board.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <map>
#include <optional>
#include <set>

#include "board_estimates.h"
#include "board_map.h"
#include "dates.h"
#include "rotation_facts.h"
#include "ship_name.h"

namespace blocktime {

using namespace std::chrono;

namespace {

struct DayLeg {
    std::int64_t scheduledLegId = 0, journeyLegId = 0;
    sys_seconds out, in;
    bool departed = false;
    sys_seconds blockOut, takeoff, landing, blockIn;  // departed legs only
};

struct BoardShip {
    std::int64_t airplaneId = 0, journeyId = 0;
    bool paused = false;
    std::string icao;
};

sys_seconds instantAt(db::Statement& q, int col) { return parseInstant(q.text(col)).value_or(sys_seconds{}); }

std::vector<BoardShip> loadShips(db::Database& db) {
    std::vector<BoardShip> ships;
    db::Statement q(db, "SELECT r.airplane_id, r.journey_id, r.paused, p.icao_code FROM rotation_ship r"
                        " JOIN airplane a USING (airplane_id) JOIN airport p ON p.airport_id = a.location_airport_id"
                        " ORDER BY r.airplane_id");
    while (q.next()) ships.push_back({q.integer(0), q.integer(1), q.integer(2) != 0, q.text(3)});
    return ships;
}

// The ship's latest day's legs, by their order in the day.
std::vector<DayLeg> loadDay(db::Database& db, std::int64_t airplaneId) {
    std::vector<DayLeg> legs;
    db::Statement q(db, "SELECT s.scheduled_leg_id, s.journey_leg_id, s.scheduled_out_at, s.scheduled_in_at,"
                        " b.block_out_at, b.takeoff_at, b.landing_at, b.block_in_at"
                        " FROM scheduled_leg s LEFT JOIN background_leg b USING (scheduled_leg_id)"
                        " WHERE s.ship_day_id = (SELECT ship_day_id FROM ship_day WHERE airplane_id = ?"
                        "  ORDER BY dispatched_at DESC LIMIT 1) ORDER BY s.day_seq");
    q.bind(1, airplaneId);
    while (q.next()) {
        DayLeg l;
        l.scheduledLegId = q.integer(0);
        l.journeyLegId = q.integer(1);
        l.out = instantAt(q, 2);
        l.in = instantAt(q, 3);
        l.departed = !q.isNull(4);
        if (l.departed) {
            l.blockOut = instantAt(q, 4);
            l.takeoff = instantAt(q, 5);
            l.landing = instantAt(q, 6);
            l.blockIn = instantAt(q, 7);
        }
        legs.push_back(l);
    }
    return legs;
}

// The journey leg the ship last parked from (any day), or 0.
std::int64_t lastParkedLeg(db::Database& db, std::int64_t airplaneId, sys_seconds now) {
    db::Statement q(db, "SELECT s.journey_leg_id FROM background_leg b JOIN scheduled_leg s USING (scheduled_leg_id)"
                        " JOIN ship_day d USING (ship_day_id) WHERE d.airplane_id = ? AND b.block_in_at <= ?"
                        " ORDER BY b.block_in_at DESC LIMIT 1");
    q.bind(1, airplaneId);
    q.bind(2, formatInstant(now));
    return q.next() ? q.integer(0) : 0;
}

// The phase a departed leg is in at `now` ("" before its first phase).
std::string phaseAt(db::Database& db, std::int64_t scheduledLegId, sys_seconds now) {
    db::Statement q(db, "SELECT phase FROM background_leg_phase WHERE scheduled_leg_id = ? AND started_at <= ?"
                        " ORDER BY seq DESC LIMIT 1");
    q.bind(1, scheduledLegId);
    q.bind(2, formatInstant(now));
    return q.next() ? q.text(0) : std::string();
}

// "FL350", "17000" (feet, below FL180: "CRUISE 17000" just fits STATUS's 12 tiles), or "" with no plan.
std::string cruiseLevel(db::Database& db, std::int64_t journeyFlightId) {
    db::Statement q(db, "SELECT cruise_altitude_ft FROM flight_plan WHERE flight_id = ?");
    q.bind(1, journeyFlightId);
    if (!q.next()) return {};
    const auto ft = q.integer(0);
    if (ft >= 18000) return std::format("FL{:03}", ft / 100);
    return std::to_string(ft);
}

// Calls 5: the air statuses from the leg's stored phases.
std::string airStatus(const std::string& phase, const std::string& level) {
    const auto withLevel = [&](const char* s) { return level.empty() ? std::string(s) : std::string(s) + " " + level; };
    if (phase == "taxi_out") return "TAXI OUT";
    if (phase == "takeoff" || phase == "climb") return withLevel("CLIMB");
    if (phase == "cruise") return withLevel("CRUISE");
    if (phase == "descent") return "DESCENT";
    if (phase == "approach" || phase == "go_around") return "APPROACH";
    if (phase == "landing") return "LANDED";
    if (phase == "taxi_in" || phase == "arrived") return "TAXI IN";
    return "PUSHBACK";
}

// Call 10: "Gate F5" → "F5", "Spot 17" → "17".
std::string gateText(const std::string& parking) {
    const auto end = parking.find_last_not_of(' ');
    if (end == std::string::npos) return {};
    const auto space = parking.find_last_of(' ', end);
    const auto start = space == std::string::npos ? 0 : space + 1;
    std::string word = parking.substr(start, end + 1 - start);
    for (char& c : word) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return word;
}

const RotationLeg* legOf(const RotationFacts& f, std::int64_t journeyLegId) {
    for (const RotationLeg& l : f.legs) {
        if (l.journeyLegId == journeyLegId) return &l;
    }
    return nullptr;
}

std::optional<LatLon> airportAt(db::Database& db, const std::string& icao) {
    db::Statement q(db, "SELECT latitude, longitude FROM airport WHERE icao_code = ?");
    q.bind(1, icao);
    if (!q.next()) return std::nullopt;
    return LatLon{q.real(0), q.real(1)};
}

seconds minutesOf(const ServiceMinutes& s) { return seconds(static_cast<int>(s.minutes * 60 + 0.5)); }

}  // namespace

FlightBoard flightBoard(db::Database& db, const Catalog& catalog, std::string_view airlineIcao, sys_seconds now,
                        int onTimeMin, const time_zone* zone) {
    FlightBoard board;
    std::vector<std::pair<sys_seconds, FlightBoardRow>> later, earlier;  // by scheduled departure, sorted at the end
    std::map<std::int64_t, std::optional<RotationFacts>> factsOf;
    std::map<std::string, std::optional<LatLon>> places;
    const auto place = [&](const std::string& icao) {
        auto it = places.find(icao);
        if (it == places.end()) it = places.emplace(icao, airportAt(db, icao)).first;
        return it->second.value_or(LatLon{});
    };
    const auto course = [&](const std::string& from, const std::string& to) {
        const LatLon a = place(from), b = place(to);
        return initialCourseDeg(a.lat, a.lon, b.lat, b.lon);
    };
    std::set<std::string> airportIcaos;
    const auto clock = [&](sys_seconds t) { return localClock(formatInstant(t), zone); };
    const auto late = [&](sys_seconds actual, sys_seconds planned) { return actual - planned > minutes(onTimeMin); };
    const auto flight = [&](const RotationLeg& l) { return std::string(airlineIcao) + " " + l.flightNumber; };
    // A leg's row: SHIP FLIGHT FROM TO GATE DEP ARR, STATUS and TIME left to the caller.
    const auto legRow = [&](const BoardShip& s, const RotationFacts& f, const RotationLeg& l, const DayLeg& d,
                            const std::string& gate) {
        FlightBoardRow r;
        r.key = std::format("leg:{}", d.scheduledLegId);
        r.airplaneId = s.airplaneId;
        r.journeyId = s.journeyId;
        r.cells = {std::to_string(s.airplaneId), flight(l), l.originIcao, l.destinationIcao, gateText(gate),
                   clock(d.out), clock(d.in), "", ""};
        r.rotation = f.name;
        r.layout = f.layout.layoutName;
        return r;
    };

    for (const BoardShip& s : loadShips(db)) {
        auto it = factsOf.find(s.journeyId);
        if (it == factsOf.end()) it = factsOf.emplace(s.journeyId, rotationFacts(db, catalog, s.journeyId)).first;
        if (!it->second) continue;
        const RotationFacts& f = *it->second;
        for (const RotationLeg& l : f.legs) airportIcaos.insert({l.originIcao, l.destinationIcao});
        const std::vector<DayLeg> day = loadDay(db, s.airplaneId);

        // Earlier today: the day's legs parked by now.
        const DayLeg* lastIn = nullptr;
        const DayLeg* flying = nullptr;
        std::vector<const DayLeg*> toFly;
        for (const DayLeg& d : day) {
            const RotationLeg* l = legOf(f, d.journeyLegId);
            if (!l) continue;
            if (d.departed && d.blockIn <= now) {
                lastIn = &d;
                FlightBoardRow r = legRow(s, f, *l, d, l->arrivalParking);
                const bool lateIn = late(d.blockIn, d.in);
                r.cells[kStatus] = lateIn ? "ARRIVED LATE" : "ARRIVED";
                r.cells[kTime] = clock(d.blockIn);
                r.statusTone = lateIn ? BoardTone::Late : BoardTone::Dim;
                r.timeTone = lateIn ? BoardTone::Late : BoardTone::OnTime;
                board.earlierOnTime += lateIn ? 0 : 1;
                earlier.emplace_back(d.out, std::move(r));
            } else if (d.departed) {
                flying = &d;
            } else if (!s.paused) {
                toFly.push_back(&d);  // a paused ship's undeparted legs are dropped once it parks
            }
        }

        // The estimates for the legs still to fly (call 7).
        std::optional<sys_seconds> freeAt;
        if (flying) {
            freeAt = flying->blockIn;
        } else if (lastIn) {
            freeAt = lastIn->blockIn;
        }
        std::vector<EstimateIn> ins;
        for (const DayLeg* d : toFly) ins.push_back({d->out, d->in, legOf(f, d->journeyLegId)->groundBeforeS});
        const std::vector<EstimateOut> est = estimateLegs(freeAt, ins);

        // Now: the ship's row.
        FlightBoardRow row;
        row.key = std::format("ship:{}", s.airplaneId);
        row.airplaneId = s.airplaneId;
        row.journeyId = s.journeyId;
        row.rotation = f.name;
        row.layout = f.layout.layoutName;
        BoardPlane plane;
        plane.airplaneId = s.airplaneId;
        plane.journeyId = s.journeyId;
        std::size_t laterFrom = 0;
        if (flying) {
            const RotationLeg& l = *legOf(f, flying->journeyLegId);
            row.cells = legRow(s, f, l, *flying, l.arrivalParking).cells;
            row.cells[kStatus] = airStatus(phaseAt(db, flying->scheduledLegId, now), cruiseLevel(db, l.measured.flightId));
            row.cells[kTime] = clock(flying->blockIn);
            row.timeTone = late(flying->blockIn, flying->in) ? BoardTone::Late : BoardTone::OnTime;
            // Call 3: under way from block out to block in; in the air along the track by share of airborne time.
            plane.airborne = true;
            plane.label = flight(l) + " · " + row.cells[kStatus];
            const LatLon from = place(l.originIcao), to = place(l.destinationIcao);
            PathPoint at{now < flying->takeoff ? from : to, course(l.originIcao, l.destinationIcao)};
            if (now >= flying->takeoff && now < flying->landing) {
                const double share = duration<double>(now - flying->takeoff) / (flying->landing - flying->takeoff);
                at = pointAlong(legPath(db, l.measured.flightId, from, to), share);
            }
            plane.lat = at.at.lat;
            plane.lon = at.at.lon;
            plane.headingDeg = at.headingDeg;
        } else if (!toFly.empty()) {
            const DayLeg& d = *toFly.front();
            const RotationLeg& l = *legOf(f, d.journeyLegId);
            const std::int64_t parkedFrom = lastParkedLeg(db, s.airplaneId, now);
            const RotationLeg* prev = parkedFrom ? legOf(f, parkedFrom) : nullptr;
            const std::string gate = prev && prev->destinationIcao == l.originIcao ? prev->arrivalParking
                                                                                 : l.originParking;
            row.cells = legRow(s, f, l, d, gate).cells;
            const sys_seconds out = est.front().out;
            std::string status = "AT GATE";
            if (!l.connecting) {
                if (lastIn && now < lastIn->blockIn + minutesOf(l.measured.deboardingBefore)) {
                    status = "DEBOARDING";
                } else if (now >= out - minutesOf(l.measured.boarding)) {
                    status = "BOARDING";
                }
            }
            row.cells[kStatus] = status;
            row.cells[kTime] = clock(out);
            row.timeTone = late(out, d.out) ? BoardTone::Late : BoardTone::OnTime;
            laterFrom = 1;
            plane.label = std::format("{} · {} {}→{}", shipLabel(s.airplaneId), flight(l), l.originIcao,
                                      l.destinationIcao);
            plane.headingDeg = course(l.originIcao, l.destinationIcao);
        } else {
            row.cells[kShip] = std::to_string(s.airplaneId);
            row.cells[kFrom] = s.icao;
            const std::int64_t parkedFrom = lastParkedLeg(db, s.airplaneId, now);
            const RotationLeg* prev = parkedFrom ? legOf(f, parkedFrom) : nullptr;
            const bool parkedHere = prev && prev->destinationIcao == s.icao;
            if (s.paused) {
                row.cells[kStatus] = "PAUSED";
            } else {
                if (parkedHere) row.cells[kGate] = gateText(prev->arrivalParking);
                row.cells[kStatus] = "NIGHT STOP";
            }
            plane.label = shipLabel(s.airplaneId) + " · " + row.cells[kStatus];
            // Its day done: still pointing along the leg that brought it here.
            if (parkedHere) plane.headingDeg = course(prev->originIcao, prev->destinationIcao);
        }
        if (!plane.airborne) {
            const LatLon here = place(s.icao);
            plane.lat = here.lat;
            plane.lon = here.lon;
        }
        board.planes.push_back(std::move(plane));
        board.now.push_back(std::move(row));

        // Later today: the rest, with their remarks.
        for (std::size_t k = laterFrom; k < toFly.size(); ++k) {
            const DayLeg& d = *toFly[k];
            const RotationLeg& l = *legOf(f, d.journeyLegId);
            FlightBoardRow r = legRow(s, f, l, d, l.originParking);
            const bool delayed = late(est[k].out, d.out);
            r.cells[kStatus] = delayed ? "DELAYED" : "ON TIME";
            r.cells[kTime] = clock(est[k].out);
            r.statusTone = delayed ? BoardTone::Late : BoardTone::Plain;
            r.timeTone = delayed ? BoardTone::Late : BoardTone::OnTime;
            later.emplace_back(d.out, std::move(r));
        }
    }

    // Call 9: Later and Earlier by scheduled departure, then ship number.
    for (auto [rows, into] : {std::pair{&later, &board.later}, std::pair{&earlier, &board.earlier}}) {
        std::stable_sort(rows->begin(), rows->end(), [](const auto& a, const auto& b) {
            return a.first != b.first ? a.first < b.first : a.second.airplaneId < b.second.airplaneId;
        });
        for (auto& [out, r] : *rows) into->push_back(std::move(r));
    }
    for (const std::string& icao : airportIcaos) {
        if (const auto at = places.count(icao) ? places[icao] : airportAt(db, icao)) {
            board.airports.push_back({icao, at->lat, at->lon});
        }
    }
    return board;
}

}  // namespace blocktime
