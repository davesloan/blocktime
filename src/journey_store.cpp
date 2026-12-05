// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "journey_store.h"
#include "rotation_store.h"

#include <algorithm>
#include <format>

#include "geo.h"
#include "journey_draft.h"
#include "money.h"
#include "ship_name.h"

namespace blocktime {

namespace {

bool fail(std::string* error, std::string message) {
    if (error) *error = std::move(message);
    return false;
}

std::string trimmed(std::string_view s) {
    const auto first = s.find_first_not_of(" \t");
    if (first == std::string_view::npos) return "";
    return std::string(s.substr(first, s.find_last_not_of(" \t") - first + 1));
}

// "A", "A or B", "A, B or C".
std::string orList(const std::vector<std::string>& items) {
    std::string out;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += i + 1 == items.size() ? " or " : ", ";
        out += items[i];
    }
    return out;
}

std::string plannedFlightNumber(std::string_view airlineIcao, const std::string& number) {
    return airlineIcao.empty() ? number : std::format("{} {}", airlineIcao, number);
}

// The planned leg's refusal, or "" when no leg of the journey is planned.
std::string plannedLegRefusal(const JourneyView& j, std::string_view airlineIcao) {
    for (const JourneyLegView& leg : j.legs) {
        if (leg.planned) {
            return std::format("Cancel the planned flight {} first.", plannedFlightNumber(airlineIcao, leg.flightNumber));
        }
    }
    return "";
}

void deriveState(db::Database& db, JourneyView& j) {
    const int flown = j.legsFlown();
    if (!j.legs.empty() && flown == static_cast<int>(j.legs.size())) {
        j.state = JourneyState::Complete;
        j.nextLeg.reset();
        return;
    }
    j.state = j.airplaneId ? JourneyState::Flying : flown > 0 ? JourneyState::Paused : JourneyState::Planned;
    if (flown > 0) {
        // The first unflown leg after the most recently flown one, wrapping (D-309).
        db::Statement latest(db, "SELECT l.seq FROM journey_leg l JOIN journey_leg_flight jf USING (journey_leg_id)"
                                 " JOIN flight f USING (flight_id) WHERE l.journey_id = ?"
                                 " ORDER BY f.block_in_at DESC, l.seq DESC LIMIT 1");
        latest.bind(1, j.id);
        if (!latest.next()) return;
        const int seq = static_cast<int>(latest.integer(0));
        const auto it = std::find_if(j.legs.begin(), j.legs.end(), [&](const JourneyLegView& l) { return l.seq == seq; });
        const std::size_t last = static_cast<std::size_t>(it - j.legs.begin());
        for (std::size_t k = 1; k <= j.legs.size(); ++k) {
            const std::size_t i = (last + k) % j.legs.size();
            if (!j.legs[i].flightId) {
                j.nextLeg = i;
                return;
            }
        }
        return;
    }
    if (!j.airplaneId) return;
    // Started, nothing flown, a leg planned: that leg, which may be a later chain start the ship was clicked on (D-317).
    for (std::size_t i = 0; i < j.legs.size(); ++i) {
        if (j.legs[i].planned) {
            j.nextLeg = i;
            return;
        }
    }
    // Started, nothing flown: the first leg starting a chain where the ship is.
    db::Statement at(db, "SELECT p.icao_code FROM airplane a JOIN airport p ON p.airport_id = a.location_airport_id"
                         " WHERE a.airplane_id = ?");
    at.bind(1, *j.airplaneId);
    if (!at.next()) return;
    const std::string icao = at.text(0);
    for (std::size_t i = 0; i < j.legs.size(); ++i) {
        if (!j.legs[i].connecting && j.legs[i].originIcao == icao) {
            j.nextLeg = i;
            return;
        }
    }
}

std::vector<std::int64_t> journeyIds(db::Database& db, std::string_view where, std::optional<std::int64_t> value) {
    db::Statement q(db, std::string("SELECT journey_id FROM journey") + std::string(where));
    if (value) q.bind(1, *value);
    std::vector<std::int64_t> ids;
    while (q.next()) ids.push_back(q.integer(0));
    return ids;
}

// A ship as start and resume check it.
struct ShipRow {
    std::int64_t id = 0, layoutId = 0;
    std::string layoutName, icao;
    bool returned = false, awaitingDelivery = false, planned = false;
    std::optional<std::string> journeyName;
};

std::optional<ShipRow> shipRow(db::Database& db, std::int64_t airplaneId) {
    db::Statement q(db, "SELECT a.airplane_id, a.layout_id, l.name, p.icao_code, a.returned_on IS NOT NULL,"
                        " a.awaiting_delivery, EXISTS (SELECT 1 FROM planned_flight pf WHERE pf.airplane_id ="
                        " a.airplane_id), (SELECT j.name FROM journey j WHERE j.airplane_id = a.airplane_id)"
                        " FROM airplane a JOIN layout l USING (layout_id)"
                        " JOIN airport p ON p.airport_id = a.location_airport_id WHERE a.airplane_id = ?");
    q.bind(1, airplaneId);
    if (!q.next()) return std::nullopt;
    ShipRow s{q.integer(0), q.integer(1), q.text(2), q.text(3), q.integer(4) != 0, q.integer(5) != 0,
              q.integer(6) != 0, std::nullopt};
    if (!q.isNull(7)) s.journeyName = q.text(7);
    return s;
}

std::int64_t layoutIdOf(db::Database& db, std::int64_t journeyId) {
    db::Statement q(db, "SELECT layout_id FROM journey WHERE journey_id = ?");
    q.bind(1, journeyId);
    return q.next() ? q.integer(0) : 0;
}

// Why the ship can't take the journey on, wherever it is; "" when it can.
std::string shipRefusal(db::Database& db, const JourneyView& j, std::int64_t airplaneId,
                        std::optional<ShipRow>& ship) {
    ship = shipRow(db, airplaneId);
    const std::string label = shipLabel(airplaneId);
    if (!ship || ship->returned) return label + " isn't in the fleet.";
    if (ship->awaitingDelivery) return label + " hasn't been delivered yet.";
    if (ship->layoutId != layoutIdOf(db, j.id)) {
        return std::format("{} is a {}; {} is flown by {} ships.", label, ship->layoutName, j.name, j.layoutName);
    }
    if (std::string why = onRotationRefusal(db, airplaneId); !why.empty()) return why;  // D-338
    if (ship->journeyName) return std::format("{} is on the journey {}.", label, *ship->journeyName);
    if (ship->planned) return label + " has a flight planned. Settle or cancel it first.";
    return "";
}

// The origins of the legs that start a chain (not connecting), unique, in leg order.
std::vector<std::string> chainStarts(const JourneyView& j) {
    std::vector<std::string> out;
    for (const JourneyLegView& l : j.legs) {
        if (!l.connecting && std::find(out.begin(), out.end(), l.originIcao) == out.end()) out.push_back(l.originIcao);
    }
    return out;
}

// The origin of the chain a connecting leg belongs to: back to the leg that isn't connecting.
std::string chainStartOf(const JourneyView& j, std::size_t i) {
    for (std::size_t k = 0; k < j.legs.size(); ++k) {
        const std::size_t at = (i + j.legs.size() - k) % j.legs.size();
        if (!j.legs[at].connecting) return j.legs[at].originIcao;
    }
    return j.startIcao;
}

bool setShip(db::Database& db, std::int64_t journeyId, std::optional<std::int64_t> airplaneId, std::string* error) {
    db::Statement u(db, "UPDATE journey SET airplane_id = ? WHERE journey_id = ?");
    if (airplaneId) {
        u.bind(1, *airplaneId);
    } else {
        u.bindNull(1);
    }
    u.bind(2, journeyId);
    if (!u.run()) return fail(error, "Couldn't save it: " + u.error());
    return true;
}

bool insertLeg(db::Database& db, std::int64_t journeyId, int seq, const DraftLeg& leg, bool connecting,
               std::string* error) {
    db::Statement q(db, "INSERT INTO journey_leg (journey_id, seq, destination_airport_id, connecting, flight_number)"
                        " VALUES (?, ?, (SELECT airport_id FROM airport WHERE icao_code = ?), ?, ?)");
    q.bind(1, journeyId);
    q.bind(2, static_cast<std::int64_t>(seq));
    q.bind(3, leg.destinationIcao);
    q.bind(4, static_cast<std::int64_t>(connecting ? 1 : 0));
    q.bind(5, leg.flightNumber);
    if (!q.run()) return fail(error, "Couldn't save it: " + q.error());
    return true;
}

}  // namespace

double JourneyView::totalNm() const {
    double total = 0;
    for (const JourneyLegView& l : legs) total += l.distanceNm;
    return total;
}

int JourneyView::legsFlown() const {
    return static_cast<int>(std::count_if(legs.begin(), legs.end(), [](const JourneyLegView& l) {
        return l.flightId.has_value();
    }));
}

static JourneyDraft draftOf(const NewJourney& nj) {
    JourneyDraft d;
    d.name = nj.name;
    d.layoutName = nj.layoutName;
    d.startIcao = nj.startIcao;
    d.firstFlightNumber = nj.firstFlightNumber;
    d.skip = nj.skip;
    for (const NewJourney::Leg& l : nj.legs) d.legs.push_back({l.destinationIcao, l.connecting, std::nullopt});
    return d;
}

std::optional<std::int64_t> createJourney(db::Database& db, const NewJourney& nj, std::string* error) {
    const auto refuse = [&](std::string message) -> std::optional<std::int64_t> {
        fail(error, std::move(message));
        return std::nullopt;
    };
    const JourneyDraft draft = draftOf(nj);
    const DraftCheck check = checkDraft(db, nullptr, draft);
    if (std::string why = draftRefusal(check, draft); !why.empty()) return refuse(why);
    const std::string name = trimmed(nj.name);

    db::Transaction tx(db);
    if (!tx.active()) return refuse("Couldn't start a transaction: " + tx.error());
    db::Statement insert(db, "INSERT INTO journey (name, layout_id, start_airport_id, first_flight_number, created_at)"
                             " VALUES (?, (SELECT layout_id FROM layout WHERE name = ?),"
                             " (SELECT airport_id FROM airport WHERE icao_code = ?), ?, ?)");
    insert.bind(1, name);
    insert.bind(2, nj.layoutName);
    insert.bind(3, nj.startIcao);
    insert.bind(4, static_cast<std::int64_t>(nj.firstFlightNumber));
    insert.bind(5, nj.createdAt);
    if (!insert.run()) return refuse("Couldn't save it: " + insert.error());
    const std::int64_t id = db.lastInsertRowId();
    for (std::size_t d = 0; d < 10; ++d) {
        if (!nj.skip.test(d)) continue;
        db::Statement digit(db, "INSERT INTO journey_skipped_digit (journey_id, digit) VALUES (?, ?)");
        digit.bind(1, id);
        digit.bind(2, static_cast<std::int64_t>(d));
        if (!digit.run()) return refuse("Couldn't save it: " + digit.error());
    }
    for (std::size_t i = 0; i < check.legs.size(); ++i) {
        if (!insertLeg(db, id, static_cast<int>(i) + 1, check.legs[i], draft.legs[i].connecting, error)) {
            return std::nullopt;
        }
    }
    std::string commitError;
    if (!tx.commit(&commitError)) return refuse("Couldn't save it: " + commitError);
    return id;
}

bool updateJourney(db::Database& db, std::int64_t journeyId, const JourneyDraft& draftIn, std::string* error,
                   std::string_view airlineIcao) {
    const auto j = loadJourney(db, journeyId);
    if (!j) return fail(error, "That journey isn't in the database.");
    JourneyDraft draft = draftIn;
    draft.journeyId = journeyId;

    // Locked legs: kept, unchanged and in the same loop order.
    std::vector<const JourneyLegView*> locked;
    bool anyFlown = false;
    for (const JourneyLegView& l : j->legs) {
        if (l.flightId || l.planned) locked.push_back(&l);
        anyFlown = anyFlown || l.flightId.has_value();
    }
    const auto lockedText = [&](const JourneyLegView& l) {
        return l.flightId ? std::format("Leg {} was flown; it can't change.", l.seq)
                          : std::format("Leg {} is planned ({}); it can't change.", l.seq,
                                        plannedFlightNumber(airlineIcao, l.flightNumber));
    };
    std::vector<std::size_t> positions;
    for (const JourneyLegView* l : locked) {
        const auto it = std::find_if(draft.legs.begin(), draft.legs.end(),
                                     [&](const JourneyDraft::Leg& d) { return d.legId == l->id; });
        if (it == draft.legs.end() || it->destinationIcao != l->destinationIcao || it->connecting != l->connecting) {
            return fail(error, lockedText(*l));
        }
        positions.push_back(static_cast<std::size_t>(it - draft.legs.begin()));
    }
    int descents = 0;
    for (std::size_t k = 0; k < positions.size(); ++k) {
        if (positions[(k + 1) % positions.size()] <= positions[k]) ++descents;
    }
    if (positions.size() > 1 && descents > 1) return fail(error, "The flown legs can't be put in another order.");
    if (!locked.empty()) {
        const std::string once = anyFlown ? "once a leg is flown." : "once a leg is planned.";
        if (draft.layoutName != j->layoutName) return fail(error, "The layout can't change " + once);
        if (draft.startIcao != j->startIcao) return fail(error, "The start can't change " + once);
        if (draft.firstFlightNumber != j->firstFlightNumber) return fail(error, "The starting number can't change " + once);
        if (draft.skip != j->skip) return fail(error, "The skipped digits can't change " + once);
    } else if (j->airplaneId && draft.layoutName != j->layoutName) {
        return fail(error, std::format("The layout can't change while {} is on the journey.", shipLabel(*j->airplaneId)));
    }

    const DraftCheck check = checkDraft(db, nullptr, draft);
    if (std::string why = draftRefusal(check, draft); !why.empty()) return fail(error, why);

    if (locked.empty() && j->airplaneId) {
        const auto ship = shipRow(db, *j->airplaneId);
        bool canStart = false;
        for (std::size_t i = 0; ship && i < check.legs.size(); ++i) {
            canStart = canStart || (check.legs[i].originIcao == ship->icao && !draft.legs[i].connecting);
        }
        if (!canStart) {
            const std::string at = ship ? ship->icao : "?";
            return fail(error, std::format("{} is at {}: keep a leg from {} that isn't connecting.",
                                           shipLabel(*j->airplaneId), at, at));
        }
    }

    db::Transaction tx(db);
    if (!tx.active()) return fail(error, "Couldn't start a transaction: " + tx.error());
    const auto run = [&](db::Statement& q) { return q.run() ? true : fail(error, "Couldn't save it: " + q.error()); };
    db::Statement drop(db, "DELETE FROM journey_leg WHERE journey_id = ?"
                           " AND NOT EXISTS (SELECT 1 FROM journey_leg_flight f WHERE f.journey_leg_id ="
                           " journey_leg.journey_leg_id) AND NOT EXISTS (SELECT 1 FROM planned_flight_journey_leg p"
                           " WHERE p.journey_leg_id = journey_leg.journey_leg_id)");
    drop.bind(1, journeyId);
    if (!run(drop)) return false;
    db::Statement aside(db, "UPDATE journey_leg SET seq = seq + 10000 WHERE journey_id = ?");
    aside.bind(1, journeyId);
    if (!run(aside)) return false;
    for (std::size_t i = 0; i < check.legs.size(); ++i) {
        const int seq = static_cast<int>(i) + 1;
        if (check.legs[i].locked) {
            db::Statement q(db, "UPDATE journey_leg SET seq = ? WHERE journey_leg_id = ?");
            q.bind(1, static_cast<std::int64_t>(seq));
            q.bind(2, *draft.legs[i].legId);
            if (!run(q)) return false;
        } else if (!insertLeg(db, journeyId, seq, check.legs[i], draft.legs[i].connecting, error)) {
            return false;
        }
    }
    db::Statement row(db, "UPDATE journey SET name = ?, layout_id = (SELECT layout_id FROM layout WHERE name = ?),"
                          " start_airport_id = (SELECT airport_id FROM airport WHERE icao_code = ?),"
                          " first_flight_number = ? WHERE journey_id = ?");
    row.bind(1, trimmed(draft.name));
    row.bind(2, draft.layoutName);
    row.bind(3, draft.startIcao);
    row.bind(4, static_cast<std::int64_t>(draft.firstFlightNumber));
    row.bind(5, journeyId);
    if (!run(row)) return false;
    if (locked.empty()) {
        db::Statement clear(db, "DELETE FROM journey_skipped_digit WHERE journey_id = ?");
        clear.bind(1, journeyId);
        if (!run(clear)) return false;
        for (std::size_t d = 0; d < 10; ++d) {
            if (!draft.skip.test(d)) continue;
            db::Statement digit(db, "INSERT INTO journey_skipped_digit (journey_id, digit) VALUES (?, ?)");
            digit.bind(1, journeyId);
            digit.bind(2, static_cast<std::int64_t>(d));
            if (!run(digit)) return false;
        }
    }
    std::string commitError;
    if (!tx.commit(&commitError)) return fail(error, "Couldn't save it: " + commitError);
    return true;
}

std::optional<JourneyView> loadJourney(db::Database& db, std::int64_t journeyId) {
    db::Statement q(db, "SELECT j.journey_id, j.name, l.name, t.code, t.family, s.icao_code, s.name, s.latitude,"
                        " s.longitude, j.airplane_id, j.first_flight_number, s.city FROM journey j"
                        " JOIN layout l USING (layout_id) JOIN aircraft_type t USING (aircraft_type_id)"
                        " JOIN airport s ON s.airport_id = j.start_airport_id WHERE j.journey_id = ?");
    q.bind(1, journeyId);
    if (!q.next()) return std::nullopt;
    JourneyView j;
    j.id = q.integer(0);
    j.name = q.text(1);
    j.layoutName = q.text(2);
    j.typeCode = q.text(3);
    j.family = q.text(4);
    j.startIcao = q.text(5);
    j.startName = q.text(6);
    double lat = q.real(7), lon = q.real(8);
    if (!q.isNull(9)) j.airplaneId = q.integer(9);
    j.firstFlightNumber = static_cast<int>(q.integer(10));
    j.startCity = q.text(11).empty() ? j.startName : q.text(11);

    db::Statement digits(db, "SELECT digit FROM journey_skipped_digit WHERE journey_id = ?");
    digits.bind(1, journeyId);
    while (digits.next()) j.skip.set(static_cast<std::size_t>(digits.integer(0)));

    db::Statement legs(db, "SELECT l.journey_leg_id, l.seq, d.icao_code, d.name, d.latitude, d.longitude,"
                           " l.connecting, l.flight_number, jf.flight_id, p.planned_flight_id IS NOT NULL, d.city, fl.log_flight_id"
                           " FROM journey_leg l JOIN airport d ON d.airport_id = l.destination_airport_id"
                           " LEFT JOIN journey_leg_flight jf ON jf.journey_leg_id = l.journey_leg_id"
                           " LEFT JOIN flight fl ON fl.flight_id = jf.flight_id"
                           " LEFT JOIN planned_flight_journey_leg p ON p.journey_leg_id = l.journey_leg_id"
                           " WHERE l.journey_id = ? ORDER BY l.seq");
    legs.bind(1, journeyId);
    std::string origin = j.startIcao, originName = j.startName, originCity = j.startCity;
    while (legs.next()) {
        JourneyLegView leg;
        leg.id = legs.integer(0);
        leg.seq = static_cast<int>(legs.integer(1));
        leg.originIcao = origin;
        leg.originName = originName;
        leg.originCity = originCity;
        leg.destinationIcao = legs.text(2);
        leg.destinationName = legs.text(3);
        leg.destinationCity = legs.text(10).empty() ? leg.destinationName : legs.text(10);
        const double dlat = legs.real(4), dlon = legs.real(5);
        leg.originLat = lat;
        leg.originLon = lon;
        leg.destLat = dlat;
        leg.destLon = dlon;
        leg.distanceNm = distanceMeters(lat, lon, dlat, dlon) / 1852.0;
        leg.courseDeg = initialCourseDeg(lat, lon, dlat, dlon);
        leg.connecting = legs.integer(6) != 0;
        leg.flightNumber = legs.text(7);
        if (!legs.isNull(8)) {
            leg.flightId = legs.integer(8);
            leg.logFlightId = legs.text(11);
        }
        leg.planned = legs.integer(9) != 0;
        origin = leg.destinationIcao;
        originName = leg.destinationName;
        originCity = leg.destinationCity;
        lat = dlat;
        lon = dlon;
        j.legs.push_back(std::move(leg));
    }
    deriveState(db, j);
    return j;
}

std::vector<JourneyView> listJourneys(db::Database& db) {
    std::vector<JourneyView> out;
    for (const std::int64_t id : journeyIds(db, " ORDER BY name", std::nullopt)) {
        if (auto j = loadJourney(db, id)) out.push_back(std::move(*j));
    }
    const auto rank = [](JourneyState s) {
        switch (s) {
            case JourneyState::Flying: return 0;
            case JourneyState::Paused: return 1;
            case JourneyState::Planned: return 2;
            case JourneyState::Complete: return 3;
        }
        return 4;
    };
    std::stable_sort(out.begin(), out.end(),
                     [&](const JourneyView& a, const JourneyView& b) { return rank(a.state) < rank(b.state); });
    return out;
}

std::optional<JourneyView> journeyOfAirplane(db::Database& db, std::int64_t airplaneId) {
    const auto ids = journeyIds(db, " WHERE airplane_id = ?", airplaneId);
    if (ids.empty()) return std::nullopt;
    return loadJourney(db, ids.front());
}

std::vector<std::int64_t> shipsThatCanFly(db::Database& db, const JourneyView& j) {
    std::vector<std::string> places;
    if (j.state == JourneyState::Planned) {
        places = chainStarts(j);
    } else if (j.state == JourneyState::Paused && j.nextLeg) {
        places = {j.legs[*j.nextLeg].originIcao};
    }
    std::vector<std::int64_t> ships;
    if (places.empty()) return ships;
    db::Statement q(db, "SELECT a.airplane_id, p.icao_code FROM airplane a"
                        " JOIN airport p ON p.airport_id = a.location_airport_id"
                        " WHERE a.layout_id = ? AND a.returned_on IS NULL AND a.awaiting_delivery = 0"
                        " AND NOT EXISTS (SELECT 1 FROM journey x WHERE x.airplane_id = a.airplane_id)"
                        " AND NOT EXISTS (SELECT 1 FROM rotation_ship r WHERE r.airplane_id = a.airplane_id)"
                        " AND NOT EXISTS (SELECT 1 FROM planned_flight pf WHERE pf.airplane_id = a.airplane_id)"
                        " ORDER BY a.airplane_id");
    q.bind(1, layoutIdOf(db, j.id));
    while (q.next()) {
        if (std::find(places.begin(), places.end(), q.text(1)) != places.end()) ships.push_back(q.integer(0));
    }
    return ships;
}

bool startJourney(db::Database& db, std::int64_t journeyId, std::int64_t airplaneId, std::string* error) {
    const auto j = loadJourney(db, journeyId);
    if (!j) return fail(error, "That journey isn't in the database.");
    if (j->airplaneId) {
        return fail(error, std::format("{} is already flying with {}.", j->name, shipLabel(*j->airplaneId)));
    }
    if (j->state == JourneyState::Complete) return fail(error, std::format("{} is complete.", j->name));
    if (j->state == JourneyState::Paused) return fail(error, std::format("{} is paused: resume it instead.", j->name));
    std::optional<ShipRow> ship;
    if (std::string why = shipRefusal(db, *j, airplaneId, ship); !why.empty()) return fail(error, why);
    const auto starts = chainStarts(*j);
    if (std::find(starts.begin(), starts.end(), ship->icao) == starts.end()) {
        for (std::size_t i = 0; i < j->legs.size(); ++i) {
            if (j->legs[i].originIcao == ship->icao) {
                return fail(error, std::format("A journey is joined at the start of a connecting chain: {}.",
                                               chainStartOf(*j, i)));
            }
        }
        return fail(error, std::format("{} is at {}; {} can start at {}.", shipLabel(airplaneId), ship->icao, j->name,
                                       orList(starts)));
    }
    return setShip(db, journeyId, airplaneId, error);
}

bool pauseJourney(db::Database& db, std::int64_t journeyId, std::string* error, std::string_view airlineIcao) {
    const auto j = loadJourney(db, journeyId);
    if (!j) return fail(error, "That journey isn't in the database.");
    if (j->state != JourneyState::Flying) return fail(error, std::format("{} isn't flying.", j->name));
    if (std::string why = plannedLegRefusal(*j, airlineIcao); !why.empty()) return fail(error, why);
    return setShip(db, journeyId, std::nullopt, error);
}

bool resumeJourney(db::Database& db, std::int64_t journeyId, std::int64_t airplaneId, std::string* error) {
    const auto j = loadJourney(db, journeyId);
    if (!j) return fail(error, "That journey isn't in the database.");
    if (j->state != JourneyState::Paused || !j->nextLeg) return fail(error, std::format("{} isn't paused.", j->name));
    std::optional<ShipRow> ship;
    if (std::string why = shipRefusal(db, *j, airplaneId, ship); !why.empty()) return fail(error, why);
    const std::string& from = j->legs[*j->nextLeg].originIcao;
    if (ship->icao != from) {
        return fail(error, std::format("{} is at {}; {} goes on from {}.", shipLabel(airplaneId), ship->icao, j->name,
                                       from));
    }
    return setShip(db, journeyId, airplaneId, error);
}

bool deleteJourney(db::Database& db, std::int64_t journeyId, std::string* error, std::string_view airlineIcao) {
    const auto j = loadJourney(db, journeyId);
    if (!j) return fail(error, "That journey isn't in the database.");
    if (std::string why = plannedLegRefusal(*j, airlineIcao); !why.empty()) return fail(error, why);
    // A rotation's ships and its flown background legs point at it (D-337, D-338).
    db::Statement rot(db, "SELECT EXISTS (SELECT 1 FROM rotation_ship WHERE journey_id = ?1),"
                          " EXISTS (SELECT 1 FROM ship_day WHERE journey_id = ?1)");
    rot.bind(1, journeyId);
    if (rot.next() && rot.integer(0) != 0) {
        return fail(error, std::format("{} has ships on its rotation: remove them first.", j->name));
    }
    if (rot.integer(1) != 0) {
        return fail(error, std::format("{} has flown background legs, and their history needs it.", j->name));
    }
    db::Statement d(db, "DELETE FROM journey WHERE journey_id = ?");
    d.bind(1, journeyId);
    if (!d.run()) return fail(error, "Couldn't delete it: " + d.error());
    return true;
}

FlightKind journeyKind(std::string_view role) {
    return role == "freighter" ? FlightKind::Cargo : role == "executive" ? FlightKind::Vip : FlightKind::Passenger;
}

std::optional<LoadRoll> journeyLegLoads(db::Database& db, const FlightAirplane& airplane, const JourneyView& j,
                                        std::size_t i, bool fullIfUnflown, std::size_t* carriedFromLeg,
                                        std::string* error) {
    const std::size_t n = j.legs.size();
    const JourneyLegView& leg = j.legs.at(i);
    const FlightKind kind = journeyKind(airplane.role);
    const auto full = [&] {
        LoadRoll l;
        if (kind == FlightKind::Vip) {  // every seat (D-308)
            for (const Cabin& c : airplane.cabins) l.cabins.push_back({c.cabinClass, c.seats});
        } else {
            l = fullLoads(airplane.cabins, airplane.holds, airplane.limits, kind);
        }
        return l;
    };
    if (!leg.connecting) return full();
    // The chain's start: back to the leg that isn't connecting.
    std::size_t start = i;
    for (std::size_t k = 1; k < n && j.legs[start].connecting; ++k) start = (i + n - k) % n;
    if (carriedFromLeg) *carriedFromLeg = start;
    // The load as flown is the previous leg's flight's: each leg of a chain carries it on. Before that leg is flown,
    // the page's preview looks further back up the chain, then takes a full load.
    std::optional<std::int64_t> flightId;
    for (std::size_t at = (i + n - 1) % n;; at = (at + n - 1) % n) {
        if (j.legs[at].flightId) {
            flightId = j.legs[at].flightId;
            break;
        }
        if (!fullIfUnflown) {
            fail(error, std::format("Leg {} carries leg {}'s load, and leg {} isn't flown yet.", leg.seq,
                                    j.legs[at].seq, j.legs[at].seq));
            return std::nullopt;
        }
        if (at == start) break;
    }
    if (!flightId) return full();
    LoadRoll l;
    db::Statement cargo(db, "SELECT cargo_lb FROM flight WHERE flight_id = ?");
    cargo.bind(1, *flightId);
    if (!cargo.next()) {
        fail(error, "Couldn't read the previous leg's flight.");
        return std::nullopt;
    }
    l.cargoLb = static_cast<int>(cargo.integer(0));
    db::Statement cabins(db, "SELECT cabin_class, passengers FROM flight_cabin WHERE flight_id = ?");
    cabins.bind(1, *flightId);
    std::vector<CabinLoad> flown;
    while (cabins.next()) flown.push_back({cabins.text(0), static_cast<int>(cabins.integer(1))});
    for (const Cabin& c : airplane.cabins) {  // in the layout's cabin order, like a full load
        for (const CabinLoad& f : flown) {
            if (f.cabinClass == c.cabinClass) l.cabins.push_back(f);
        }
    }
    return l;
}

bool canStartAtLeg(const JourneyView& j, std::size_t i, std::string_view shipIcao) {
    if (i >= j.legs.size() || j.legsFlown() > 0) return false;
    if (std::any_of(j.legs.begin(), j.legs.end(), [](const JourneyLegView& l) { return l.planned; })) return false;
    return !j.legs[i].connecting && j.legs[i].originIcao == shipIcao;
}

std::optional<JourneyLegPlan> nextLegPlan(db::Database& db, const FlightAirplane& airplane, std::string* error,
                                          std::optional<std::size_t> chosenLeg) {
    const auto refuse = [&](std::string message) -> std::optional<JourneyLegPlan> {
        fail(error, std::move(message));
        return std::nullopt;
    };
    const auto j = journeyOfAirplane(db, airplane.airplaneId);
    if (!j) return refuse(std::format("{} isn't on a journey.", shipLabel(airplane.airplaneId)));
    if (!j->nextLeg) return refuse(std::format("{} has no leg to fly.", j->name));
    const std::size_t i =
        chosenLeg && canStartAtLeg(*j, *chosenLeg, airplane.originIcao) ? *chosenLeg : *j->nextLeg;
    const JourneyLegView& leg = j->legs[i];
    if (leg.originIcao != airplane.originIcao) {
        return refuse(std::format("{} is at {}; {}'s next leg starts at {}.", shipLabel(airplane.airplaneId),
                                  airplane.originIcao, j->name, leg.originIcao));
    }
    JourneyLegPlan plan;
    plan.journeyLegId = leg.id;
    plan.journeyName = j->name;
    plan.destinationIcao = leg.destinationIcao;
    plan.flightNumber = leg.flightNumber;
    plan.kind = journeyKind(airplane.role);
    plan.connecting = leg.connecting;
    plan.legNumber = leg.seq;
    plan.legCount = static_cast<int>(j->legs.size());
    std::size_t from = 0;
    const auto loads = journeyLegLoads(db, airplane, *j, i, false, &from, error);
    if (!loads) return std::nullopt;
    plan.loads = *loads;
    if (leg.connecting) plan.carriedFromIcao = j->legs[from].originIcao;
    return plan;
}

bool linkSettledLeg(db::Database& db, std::int64_t plannedFlightId, std::int64_t flightId, std::string_view arrivalIcao,
                    bool diverted, std::string* note, std::string* error) {
    if (note) note->clear();
    db::Statement find(db, "SELECT l.journey_leg_id, l.journey_id FROM planned_flight_journey_leg p"
                           " JOIN journey_leg l ON l.journey_leg_id = p.journey_leg_id WHERE p.planned_flight_id = ?");
    find.bind(1, plannedFlightId);
    if (!find.next()) return true;  // a free flight
    const std::int64_t legId = find.integer(0), journeyId = find.integer(1);
    const auto fail = [&](std::string message) {
        if (error) *error = std::move(message);
        return false;
    };
    const auto release = [&] {
        db::Statement q(db, "UPDATE journey SET airplane_id = NULL WHERE journey_id = ?");
        q.bind(1, journeyId);
        return q.run() ? std::string() : q.error();
    };
    if (diverted) {
        if (const std::string e = release(); !e.empty()) return fail(e);
        const auto j = loadJourney(db, journeyId);
        if (!j) return fail("the journey wasn't found");
        std::string from;
        for (const JourneyLegView& leg : j->legs) {
            if (leg.id == legId) from = leg.originIcao;
        }
        if (note) {
            *note = std::format("{} is paused: the flight diverted to {}. Fly a {} to {} to resume.", j->name,
                                arrivalIcao, j->layoutName, from);
        }
        return true;
    }
    db::Statement link(db, "INSERT INTO journey_leg_flight (journey_leg_id, flight_id) VALUES (?, ?)");
    link.bind(1, legId);
    link.bind(2, flightId);
    if (!link.run()) return fail(link.error());
    const auto j = loadJourney(db, journeyId);
    if (!j) return fail("the journey wasn't found");
    if (j->legsFlown() == static_cast<int>(j->legs.size())) {
        if (const std::string e = release(); !e.empty()) return fail(e);
        if (note) *note = j->name + " is complete.";
        return true;
    }
    if (note) {
        for (const JourneyLegView& leg : j->legs) {
            if (leg.id == legId) *note = std::format("{}: leg {} of {} flown.", j->name, leg.seq, j->legs.size());
        }
    }
    return true;
}

std::string journeyNumberClash(db::Database& db, std::string_view flightNumber) {
    db::Statement q(db, "SELECT j.name FROM journey_leg l JOIN journey j USING (journey_id) WHERE l.flight_number = ?");
    q.bind(1, flightNumber);
    if (!q.next()) return "";
    return std::format("{} is a journey leg's flight number ({}).", flightNumber, q.text(0));
}

}  // namespace blocktime
