// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "planned_flight.h"
#include "rotation_store.h"

#include <algorithm>
#include <cctype>
#include <format>

#include <sqlite3.h>

#include "accepted_breakdown.h"
#include "airline_queries.h"
#include "geo.h"
#include "journey_store.h"
#include "layouts.h"
#include "ship_name.h"
#include "taxi_history.h"

namespace blocktime {

namespace {

constexpr double kMetresPerNm = 1852.0;

// The ship's layout's seats and holds (D-304).
std::vector<Cabin> cabinsOf(db::Database& db, std::int64_t airplaneId) {
    const auto layout = airplaneLayoutId(db, airplaneId);
    return layout ? layoutCabins(db, *layout) : std::vector<Cabin>{};
}

std::vector<Hold> holdsOf(db::Database& db, std::int64_t airplaneId) {
    const auto layout = airplaneLayoutId(db, airplaneId);
    return layout ? layoutHolds(db, *layout) : std::vector<Hold>{};
}

std::optional<std::int64_t> airportId(db::Database& db, const std::string& icao) {
    db::Statement q(db, "SELECT airport_id FROM airport WHERE icao_code = ?");
    q.bind(1, icao);
    if (!q.next()) return std::nullopt;
    return q.integer(0);
}

void bindText(db::Statement& q, int index, const std::string& text) {
    if (text.empty()) {
        q.bindNull(index);
    } else {
        q.bind(index, text);
    }
}

}  // namespace

std::optional<FlightAirplane> loadFlightAirplane(db::Database& db, std::int64_t airplaneId) {
    db::Statement q(db,
                    "SELECT a.airplane_id, l.name, t.code, t.family, t.role, COALESCE(sp.simbrief_airframe_id, ''),"
                    " p.icao_code, p.name, p.time_zone, p.latitude, p.longitude, t.cruise_speed_kt,"
                    " a.awaiting_delivery, COALESCE(a.free_flight_number, ''), a.hourly_lease_cents"
                    " FROM airplane a JOIN layout l USING (layout_id) JOIN aircraft_type t USING (aircraft_type_id)"
                    " LEFT JOIN simbrief_profile sp ON sp.layout_id = a.layout_id"
                    " JOIN airport p ON p.airport_id = a.location_airport_id"
                    " WHERE a.airplane_id = ? AND a.returned_on IS NULL");
    q.bind(1, airplaneId);
    if (!q.next()) return std::nullopt;
    FlightAirplane a;
    a.airplaneId = q.integer(0);
    a.layoutName = q.text(1);
    a.typeCode = q.text(2);
    a.family = q.text(3);
    a.role = q.text(4);
    a.simbriefAirframeId = q.text(5);
    a.originIcao = q.text(6);
    a.originName = q.text(7);
    a.originTimeZone = q.text(8);
    a.originLat = q.real(9);
    a.originLon = q.real(10);
    a.cruiseSpeedKt = static_cast<int>(q.integer(11));
    a.awaitingDelivery = q.integer(12) != 0;
    a.freeFlightNumber = q.text(13);
    a.hourlyLeaseCents = q.integer(14);
    a.cabins = cabinsOf(db, a.airplaneId);
    a.holds = holdsOf(db, a.airplaneId);
    const auto limits = airplaneLimits(db, a.airplaneId);
    if (!limits) return std::nullopt;
    a.limits = *limits;
    return a;
}

std::optional<FlightAirplane> layoutFlightAirplane(db::Database& db, std::string_view layoutName,
                                                   Cents hourlyLeaseCents) {
    db::Statement q(db, "SELECT l.layout_id, l.name, t.code, t.family, t.role, sp.simbrief_airframe_id, t.cruise_speed_kt"
                        " FROM layout l JOIN aircraft_type t USING (aircraft_type_id)"
                        " JOIN simbrief_profile sp ON sp.layout_id = l.layout_id WHERE l.name = ?");
    q.bind(1, std::string(layoutName));
    if (!q.next()) return std::nullopt;
    const std::int64_t layout = q.integer(0);
    const auto profile = layoutProfile(db, layout);
    if (!profile) return std::nullopt;
    FlightAirplane a;
    a.layoutName = q.text(1);
    a.typeCode = q.text(2);
    a.family = q.text(3);
    a.role = q.text(4);
    a.simbriefAirframeId = q.text(5);
    a.cruiseSpeedKt = static_cast<int>(q.integer(6));
    a.hourlyLeaseCents = hourlyLeaseCents;
    a.cabins = layoutCabins(db, layout);
    a.holds = layoutHolds(db, layout);
    a.limits = profile->limits;
    return a;
}

std::string flyRefusal(db::Database& db, std::int64_t airplaneId) {
    db::Statement q(db, "SELECT 1 FROM airplane a WHERE a.airplane_id = ? AND a.returned_on IS NULL"
                        " AND NOT EXISTS (SELECT 1 FROM simbrief_profile p WHERE p.layout_id = a.layout_id)");
    q.bind(1, airplaneId);
    if (!q.next()) return "";
    return shipLabel(airplaneId) + " needs its layout's SimBrief profile: use New screenshot on the aircraft screen.";
}

std::vector<FlightKind> allowedKinds(const FlightAirplane& a) {
    if (a.awaitingDelivery) return {FlightKind::Delivery};
    if (a.role == "executive") return {FlightKind::Vip, FlightKind::Charter};
    if (a.role == "freighter") return {FlightKind::Cargo};
    return {FlightKind::Passenger};
}

DestinationCheck checkDestination(db::Database& db, const FlightAirplane& a, std::string_view typed) {
    DestinationCheck c;
    while (!typed.empty() && std::isspace(static_cast<unsigned char>(typed.front()))) typed.remove_prefix(1);
    while (!typed.empty() && std::isspace(static_cast<unsigned char>(typed.back()))) typed.remove_suffix(1);
    std::string icao(typed);
    std::transform(icao.begin(), icao.end(), icao.begin(), [](char ch) {
        return static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    });
    const bool shaped = icao.size() == 4 && std::all_of(icao.begin(), icao.end(), [](char ch) {
                            return std::isalnum(static_cast<unsigned char>(ch)) != 0;
                        });
    if (!shaped) {
        c.message = "Type a 4-letter ICAO code.";
        return c;
    }
    c.icao = icao;
    db::Statement q(db, "SELECT name, latitude, longitude, longest_runway_ft FROM airport WHERE icao_code = ?");
    q.bind(1, icao);
    if (!q.next()) {
        c.message = icao + " isn't in the airport data.";
        return c;
    }
    if (icao == a.originIcao) {
        c.message = std::format("{} is already at {}.", shipLabel(a.airplaneId), icao);
        return c;
    }
    const int runway = static_cast<int>(q.integer(3));
    if (runway < a.limits.minRunwayFt) {
        c.message = std::format("{}'s longest runway is {} ft; {} needs {} ft.", icao, formatNumber(runway),
                                shipLabel(a.airplaneId), formatNumber(a.limits.minRunwayFt));
        return c;
    }
    c.ok = true;
    c.name = q.text(0);
    c.lat = q.real(1);
    c.lon = q.real(2);
    c.distanceNm = distanceMeters(a.originLat, a.originLon, c.lat, c.lon) / kMetresPerNm;
    return c;
}

bool validFlightNumber(std::string_view number) {
    return !number.empty() && number.size() <= 4 &&
           std::all_of(number.begin(), number.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
}

namespace {

// Why the flight can't be planned as a journey leg, or as a free flight because of a journey; "" when it can (D-307).
std::string journeyLegRefusal(db::Database& db, const NewPlannedFlight& f) {
    if (std::string why = rotationFlyRefusal(db, f.airplaneId); !why.empty()) return why;  // D-338
    const auto journey = journeyOfAirplane(db, f.airplaneId);
    if (!f.journeyLegId) {
        if (journey) {
            return std::format("{} is on the journey {}: use Continue Journey.", shipLabel(f.airplaneId), journey->name);
        }
        return journeyNumberClash(db, f.flightNumber);
    }
    if (!journey) return std::format("{} isn't on a journey.", shipLabel(f.airplaneId));
    if (!journey->nextLeg) return std::format("{} has no leg to fly.", journey->name);
    const JourneyLegView& next = journey->legs[*journey->nextLeg];
    for (std::size_t i = 0; i < journey->legs.size(); ++i) {  // a chain start the ship was clicked on (D-317)
        if (journey->legs[i].id == *f.journeyLegId && canStartAtLeg(*journey, i, f.originIcao)) return "";
    }
    if (next.id != *f.journeyLegId) {
        return std::format("That isn't {}'s next leg (leg {}, {}\u2013{}).", journey->name, next.seq, next.originIcao,
                           next.destinationIcao);
    }
    return "";
}

}  // namespace

std::optional<std::int64_t> createPlannedFlight(db::Database& db, const NewPlannedFlight& f, std::string* error) {
    const auto fail = [&](std::string message) -> std::optional<std::int64_t> {
        if (error) *error = std::move(message);
        return std::nullopt;
    };
    if (const auto existing = currentPlannedFlight(db)) {
        return fail(std::format("Flight {} {}–{} is already planned.", existing->flightNumber, existing->origin,
                                existing->destination));
    }
    if (std::string why = journeyLegRefusal(db, f); !why.empty()) return fail(why);  // D-307
    const auto origin = airportId(db, f.originIcao), destination = airportId(db, f.destinationIcao);
    if (!origin || !destination) return fail("Unknown airport.");
    db::Transaction tx(db);
    if (!tx.active()) return fail("Couldn't begin a transaction.");
    db::Statement insert(db,
                         "INSERT INTO planned_flight (airplane_id, origin_airport_id, destination_airport_id,"
                         " flight_number, kind, cargo_lb, fuel_price_cents_per_100lb, planned_at, origin_runway,"
                         " destination_runway, additional_fuel_lb) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    insert.bind(1, f.airplaneId);
    insert.bind(2, *origin);
    insert.bind(3, *destination);
    insert.bind(4, f.flightNumber);
    insert.bind(5, kindCode(f.kind));
    insert.bind(6, static_cast<std::int64_t>(f.cargoLb));
    insert.bind(7, f.fuelPriceCentsPer100Lb);
    insert.bind(8, f.plannedAt);
    bindText(insert, 9, f.originRunway);
    bindText(insert, 10, f.destinationRunway);
    insert.bind(11, static_cast<std::int64_t>(f.additionalFuelLb));
    if (!insert.run()) return fail(insert.error());
    const std::int64_t id = sqlite3_last_insert_rowid(db.handle());
    for (const CabinLoad& c : f.cabins) {
        db::Statement cabin(db, "INSERT INTO planned_flight_cabin (planned_flight_id, cabin_class, passengers)"
                                " VALUES (?, ?, ?)");
        cabin.bind(1, id);
        cabin.bind(2, c.cabinClass);
        cabin.bind(3, static_cast<std::int64_t>(c.passengers));
        if (!cabin.run()) return fail(cabin.error());
    }
    if (f.journeyLegId) {
        db::Statement leg(db, "INSERT INTO planned_flight_journey_leg (planned_flight_id, journey_leg_id) VALUES (?, ?)");
        leg.bind(1, id);
        leg.bind(2, *f.journeyLegId);
        if (!leg.run()) return fail(leg.error());
    }
    std::string message;
    if (!tx.commit(&message)) return fail(message);
    return id;
}

bool updatePlannedFlight(db::Database& db, std::int64_t id, const NewPlannedFlight& f, std::string* error) {
    const auto fail = [&](std::string message) {
        if (error) *error = std::move(message);
        return false;
    };
    db::Statement isLeg(db, "SELECT 1 FROM planned_flight_journey_leg WHERE planned_flight_id = ?");
    isLeg.bind(1, id);
    if (!isLeg.next()) {  // a journey leg keeps its own number (D-307)
        if (std::string clash = journeyNumberClash(db, f.flightNumber); !clash.empty()) return fail(clash);
    }
    const auto destination = airportId(db, f.destinationIcao);
    if (!destination) return fail("Unknown airport.");
    db::Transaction tx(db);
    if (!tx.active()) return fail("Couldn't begin a transaction.");
    db::Statement update(db,
                         "UPDATE planned_flight SET destination_airport_id = ?, flight_number = ?, kind = ?,"
                         " cargo_lb = ?, fuel_price_cents_per_100lb = ?, planned_at = ?, origin_runway = ?,"
                         " destination_runway = ?, additional_fuel_lb = ? WHERE planned_flight_id = ?");
    update.bind(1, *destination);
    update.bind(2, f.flightNumber);
    update.bind(3, kindCode(f.kind));
    update.bind(4, static_cast<std::int64_t>(f.cargoLb));
    update.bind(5, f.fuelPriceCentsPer100Lb);
    update.bind(6, f.plannedAt);
    bindText(update, 7, f.originRunway);
    bindText(update, 8, f.destinationRunway);
    update.bind(9, static_cast<std::int64_t>(f.additionalFuelLb));
    update.bind(10, id);
    if (!update.run()) return fail(update.error());
    db::Statement cabins(db, "DELETE FROM planned_flight_cabin WHERE planned_flight_id = ?");
    cabins.bind(1, id);
    if (!cabins.run()) return fail(cabins.error());
    for (const CabinLoad& c : f.cabins) {
        db::Statement cabin(db, "INSERT INTO planned_flight_cabin (planned_flight_id, cabin_class, passengers)"
                                " VALUES (?, ?, ?)");
        cabin.bind(1, id);
        cabin.bind(2, c.cabinClass);
        cabin.bind(3, static_cast<std::int64_t>(c.passengers));
        if (!cabin.run()) return fail(cabin.error());
    }
    db::Statement plan(db, "DELETE FROM simbrief_plan WHERE planned_flight_id = ?");
    plan.bind(1, id);
    if (!plan.run()) return fail(plan.error());
    std::string message;
    if (!dropPlannedAcceptance(db, id, &message)) return fail(message);
    if (!tx.commit(&message)) return fail(message);
    return true;
}

namespace {

// Where a flight view is read from: the planned flight, or a settled flight (D-175). The tables have the same columns
// for what the view needs; a settled flight's destination is the planned one.
struct ViewTables {
    const char* flight;       // "planned_flight" or "flight"
    const char* key;          // its key column
    const char* destination;  // its destination column
    const char* cabins;       // "planned_flight_cabin" or "flight_cabin"
    const char* plan;         // "simbrief_plan" or "flight_plan"
    const char* parking;      // the start's spot: "NULL" for a planned flight, origin_parking for a flown one
    const char* fuelOnRecord;  // the airplane's fuel now, or the flight's at block out
};

constexpr ViewTables kPlannedTables{"planned_flight", "planned_flight_id", "destination_airport_id",
                                    "planned_flight_cabin", "simbrief_plan", "NULL", "a.fuel_on_board_lb"};
constexpr ViewTables kFlownTables{"flight", "flight_id", "planned_destination_airport_id", "flight_cabin",
                                  "flight_plan", "f.origin_parking", "f.fuel_on_record_lb"};

// The first row of `t.flight` matching `where` (bound to `whereValue` if not empty), as a view.
std::optional<PlannedFlightView> readFlightView(db::Database& db, const ViewTables& t, const std::string& where,
                                                std::string_view whereValue) {
    db::Statement q(db,
                    std::string("SELECT f.") + t.key + ", l.name, t.code, COALESCE(sp.simbrief_airframe_id, ''), o.icao_code,"
                    " o.name, d.icao_code, d.name, f.flight_number, f.kind, t.family, t.role, t.cruise_speed_kt,"
                    " f.cargo_lb, f.fuel_price_cents_per_100lb, f.planned_at, COALESCE(f.origin_runway, ''),"
                    " COALESCE(f.destination_runway, ''), o.latitude, o.longitude, d.latitude, d.longitude,"
                    " a.airplane_id, COALESCE(" + t.parking + ", ''), IIF(o.city = '', o.name, o.city),"
                    " IIF(d.city = '', d.name, d.city), " + t.fuelOnRecord + ", f.additional_fuel_lb, a.hourly_lease_cents" +
                    " FROM " + t.flight + " f JOIN airplane a USING (airplane_id)"
                    " JOIN layout l ON l.layout_id = a.layout_id JOIN aircraft_type t USING (aircraft_type_id)"
                    " LEFT JOIN simbrief_profile sp ON sp.layout_id = a.layout_id"
                    " JOIN airport o ON o.airport_id = f.origin_airport_id"
                    " JOIN airport d ON d.airport_id = f." + t.destination + " " + where +
                    " ORDER BY f." + t.key + " LIMIT 1");
    if (!whereValue.empty()) q.bind(1, whereValue);
    if (!q.next()) return std::nullopt;
    PlannedFlightView v;
    v.id = q.integer(0);
    v.layoutName = q.text(1);
    v.typeCode = q.text(2);
    v.airframeId = q.text(3);
    v.origin = q.text(4);
    v.originName = q.text(5);
    v.destination = q.text(6);
    v.destinationName = q.text(7);
    v.flightNumber = q.text(8);
    v.kind = parseKind(q.text(9)).value_or(FlightKind::Passenger);
    v.family = q.text(10);
    v.role = q.text(11);
    v.cruiseSpeedKt = static_cast<int>(q.integer(12));
    v.cargoLb = static_cast<int>(q.integer(13));
    v.fuelPriceCentsPer100Lb = q.integer(14);
    v.plannedAt = q.text(15);
    v.originRunway = q.text(16);
    v.destinationRunway = q.text(17);
    v.distanceNm = distanceMeters(q.real(18), q.real(19), q.real(20), q.real(21)) / kMetresPerNm;
    v.loadInParking = q.text(23);
    v.originCity = q.text(24);
    v.destinationCity = q.text(25);
    v.fuelOnRecordLb = static_cast<int>(q.integer(26));
    v.additionalFuelLb = static_cast<int>(q.integer(27));
    v.hourlyLeaseCents = q.integer(28);
    const std::int64_t airplaneId = q.integer(22);
    v.airplaneId = airplaneId;
    for (const Cabin& c : cabinsOf(db, airplaneId)) v.seatsInstalled += c.seats;
    v.limits = airplaneLimits(db, airplaneId).value_or(AirplaneLimits{});
    v.holds = holdsOf(db, airplaneId);
    db::Statement weights(db, "SELECT p.empty_weight_lb, p.mtow_lb FROM simbrief_profile p JOIN airplane a"
                              " USING (layout_id) WHERE a.airplane_id = ?");
    weights.bind(1, airplaneId);
    if (weights.next()) {
        v.emptyWeightLb = static_cast<int>(weights.integer(0));
        v.mtowLb = static_cast<int>(weights.integer(1));
    }

    db::Statement cabins(db, std::string("SELECT cabin_class, passengers FROM ") + t.cabins + " WHERE " + t.key +
                                 " = ? ORDER BY CASE cabin_class WHEN 'first' THEN 0 WHEN 'business' THEN 1 ELSE 2 END");
    cabins.bind(1, v.id);
    while (cabins.next()) v.cabins.push_back({cabins.text(0), static_cast<int>(cabins.integer(1))});

    db::Statement plan(db,
                       std::string("SELECT request_id, generated_at, route, origin_runway, destination_runway,"
                                   " cruise_altitude_ft, est_block_s, ramp_fuel_lb, enroute_burn_lb,"
                                   " est_landing_weight_lb, origin_transition_altitude_ft,"
                                   " destination_transition_level_ft, ofp_json FROM ") + t.plan + " WHERE " + t.key +
                           " = ?");
    plan.bind(1, v.id);
    v.route.push_back({q.real(18), q.real(19)});
    if (plan.next()) {
        v.planFixes = parsePlanFixes(plan.text(12));
        for (const PlanFix& f : v.planFixes) v.route.push_back(f.at);
        v.brief = parsePlanBrief(plan.text(12));
        SimbriefPlan p;
        p.requestId = plan.text(0);
        p.generatedAt = plan.text(1);
        p.route = plan.text(2);
        p.originRunway = plan.text(3);
        p.destinationRunway = plan.text(4);
        p.cruiseAltitudeFt = static_cast<int>(plan.integer(5));
        p.estBlockS = static_cast<int>(plan.integer(6));
        p.rampFuelLb = static_cast<int>(plan.integer(7));
        p.enrouteBurnLb = static_cast<int>(plan.integer(8));
        p.estLandingWeightLb = static_cast<int>(plan.integer(9));
        p.originTransitionAltitudeFt = static_cast<int>(plan.integer(10));
        p.destinationTransitionLevelFt = static_cast<int>(plan.integer(11));
        p.originIcao = v.origin;
        p.destinationIcao = v.destination;
        p.airframeId = v.airframeId;
        p.units = "lbs";
        // The loads and EXTRA fuel aren't columns: read back from the stored OFP (the report's badge).
        if (const auto full = parseOfp(plan.text(12), nullptr)) {
            p.passengers = full->passengers;
            p.freightLb = full->freightLb;
            p.flightNumber = full->flightNumber;
            p.extraFuelLb = full->extraFuelLb;
        }
        v.plan = p;
    }
    v.route.push_back({q.real(20), q.real(21)});
    return v;
}

// Dave's taxi times at the two airports, else the plan's (D-212), from flights that blocked in before `before`.
void setTaxiTimes(db::Database& db, PlannedFlightView& v, std::string_view before) {
    const TaxiHistory h = taxiHistory(db, v.origin, v.destination, before);
    v.taxiOutS = h.outS.value_or(v.brief ? v.brief->taxiOutS : 0);
    v.taxiInS = h.inS.value_or(v.brief ? v.brief->taxiInS : 0);
}

}  // namespace

std::optional<PlannedFlightView> currentPlannedFlight(db::Database& db) {
    auto v = readFlightView(db, kPlannedTables, "", "");
    if (!v) return v;
    setTaxiTimes(db, *v, "");
    // The latest flight's spot, if it ended where this one starts (D-148).
    db::Statement last(db,
                       "SELECT COALESCE(l.arrival_parking, '') FROM flight l JOIN airport ap"
                       " ON ap.airport_id = l.arrival_airport_id JOIN airplane a ON a.airplane_id = l.airplane_id"
                       " WHERE a.airplane_id = ? AND ap.icao_code = ?"
                       " AND l.block_in_at = (SELECT max(block_in_at) FROM flight WHERE airplane_id = l.airplane_id)");
    last.bind(1, v->airplaneId);
    last.bind(2, std::string_view(v->origin));
    if (last.next()) v->loadInParking = last.text(0);
    if (const auto accepted = plannedAcceptance(db, v->id)) v->acceptedAt = accepted->acceptedAt;
    db::Statement leg(db, "SELECT l.journey_leg_id, j.name, l.seq,"
                          " (SELECT COUNT(*) FROM journey_leg x WHERE x.journey_id = l.journey_id)"
                          " FROM planned_flight_journey_leg p JOIN journey_leg l USING (journey_leg_id)"
                          " JOIN journey j USING (journey_id) WHERE p.planned_flight_id = ?");
    leg.bind(1, v->id);
    if (leg.next()) {
        v->journeyLegId = leg.integer(0);
        v->journeyName = leg.text(1);
        v->legNumber = static_cast<int>(leg.integer(2));
        v->legCount = static_cast<int>(leg.integer(3));
    }
    return v;
}

std::optional<PlannedFlightView> flownFlightView(db::Database& db, std::string_view logFlightId) {
    auto v = readFlightView(db, kFlownTables, "WHERE f.log_flight_id = ?", logFlightId);
    if (!v) return v;
    // Only the flights before it, so a replay shows what Live would have shown (D-213).
    db::Statement out(db, "SELECT block_out_at FROM flight WHERE log_flight_id = ?");
    out.bind(1, logFlightId);
    if (out.next()) setTaxiTimes(db, *v, out.text(0));
    // The journey leg it flew, for Live's header in a replay (D-314); none once its journey is deleted.
    db::Statement leg(db, "SELECT j.name, l.seq, (SELECT COUNT(*) FROM journey_leg x WHERE x.journey_id = l.journey_id)"
                          " FROM flight f JOIN journey_leg_flight jf USING (flight_id)"
                          " JOIN journey_leg l USING (journey_leg_id) JOIN journey j USING (journey_id)"
                          " WHERE f.log_flight_id = ?");
    leg.bind(1, logFlightId);
    if (leg.next()) {
        v->journeyName = leg.text(0);
        v->legNumber = static_cast<int>(leg.integer(1));
        v->legCount = static_cast<int>(leg.integer(2));
    }
    return v;
}

std::optional<std::string> latestFlightId(db::Database& db) {
    db::Statement q(db, "SELECT log_flight_id FROM flight ORDER BY block_in_at DESC LIMIT 1");
    if (!q.next()) return std::nullopt;
    return q.text(0);
}

bool cancelPlannedFlight(db::Database& db, std::string* error) {
    db::Transaction tx(db);
    if (!tx.active()) {
        if (error) *error = tx.error();
        return false;
    }
    std::vector<std::int64_t> ids;
    db::Statement q(db, "SELECT planned_flight_id FROM planned_flight");
    while (q.next()) ids.push_back(q.integer(0));
    for (const std::int64_t id : ids) {
        if (!dropPlannedAcceptance(db, id, error)) return false;
    }
    if (!db.exec("DELETE FROM planned_flight", error)) return false;
    return tx.commit(error);
}

bool setPlannedCargo(db::Database& db, std::int64_t plannedFlightId, int cargoLb, std::string* error) {
    db::Statement q(db, "UPDATE planned_flight SET cargo_lb = ? WHERE planned_flight_id = ?");
    q.bind(1, static_cast<std::int64_t>(cargoLb));
    q.bind(2, plannedFlightId);
    if (q.run()) return true;
    if (error) *error = q.error();
    return false;
}

bool setPlannedCabins(db::Database& db, std::int64_t plannedFlightId, const std::vector<CabinLoad>& cabins,
                      std::string* error) {
    for (const CabinLoad& c : cabins) {
        db::Statement q(db, "UPDATE planned_flight_cabin SET passengers = ? WHERE planned_flight_id = ? AND cabin_class = ?");
        q.bind(1, static_cast<std::int64_t>(c.passengers));
        q.bind(2, plannedFlightId);
        q.bind(3, c.cabinClass);
        if (!q.run()) {
            if (error) *error = q.error();
            return false;
        }
    }
    return true;
}

bool storeSimbriefPlan(db::Database& db, std::int64_t plannedFlightId, const SimbriefPlan& p, std::string_view ofpJson,
                       std::string_view importedAt, std::string* error) {
    db::Statement q(db,
                    "INSERT OR REPLACE INTO simbrief_plan (planned_flight_id, request_id, generated_at, imported_at,"
                    " route, origin_runway, destination_runway, cruise_altitude_ft, est_block_s, ramp_fuel_lb,"
                    " enroute_burn_lb, est_landing_weight_lb, origin_transition_altitude_ft,"
                    " destination_transition_level_ft, ofp_json) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    q.bind(1, plannedFlightId);
    q.bind(2, p.requestId);
    q.bind(3, p.generatedAt);
    q.bind(4, importedAt);
    q.bind(5, p.route);
    q.bind(6, p.originRunway);
    q.bind(7, p.destinationRunway);
    q.bind(8, static_cast<std::int64_t>(p.cruiseAltitudeFt));
    q.bind(9, static_cast<std::int64_t>(p.estBlockS));
    q.bind(10, static_cast<std::int64_t>(p.rampFuelLb));
    q.bind(11, static_cast<std::int64_t>(p.enrouteBurnLb));
    q.bind(12, static_cast<std::int64_t>(p.estLandingWeightLb));
    q.bind(13, static_cast<std::int64_t>(p.originTransitionAltitudeFt));
    q.bind(14, static_cast<std::int64_t>(p.destinationTransitionLevelFt));
    q.bind(15, ofpJson);
    if (q.run()) return true;
    if (error) *error = q.error();
    return false;
}

std::optional<FlightTarget> flightTarget(db::Database& db, const PlannedFlightView& flight) {
    db::Statement q(db, "SELECT t.sim_folder, o.latitude, o.longitude, a.fuel_on_board_lb, d.latitude, d.longitude"
                        " FROM planned_flight f"
                        " JOIN airplane a USING (airplane_id) JOIN layout l ON l.layout_id = a.layout_id"
                        " JOIN aircraft_type t USING (aircraft_type_id)"
                        " JOIN airport o ON o.airport_id = f.origin_airport_id"
                        " JOIN airport d ON d.airport_id = f.destination_airport_id WHERE f.planned_flight_id = ?");
    q.bind(1, flight.id);
    if (!q.next()) return std::nullopt;
    if (!flight.plan) return std::nullopt;  // dispatched without a plan: not recorded (D-250)
    FlightTarget t;
    t.accepted = plannedAcceptance(db, flight.id).has_value();
    t.plannedFlightId = flight.id;
    t.plannedAt = flight.plannedAt;
    t.simFolder = q.text(0);
    t.typeCode = flight.typeCode;
    t.airplaneId = flight.airplaneId;
    t.originIcao = flight.origin;
    t.destinationIcao = flight.destination;
    t.originLat = q.real(1);
    t.originLon = q.real(2);
    t.fuelOnRecordLb = static_cast<int>(q.integer(3));
    t.destinationLat = q.real(4);
    t.destinationLon = q.real(5);
    {  // the phases' plan values (D-124)
        t.cruiseAltitudeFt = flight.plan->cruiseAltitudeFt;
        t.transitionAltitudeFt = flight.plan->originTransitionAltitudeFt;
        t.transitionLevelFt = flight.plan->destinationTransitionLevelFt;
    }
    return t;
}

PriceInput priceInput(const PlannedFlightView& f) {
    PriceInput in;
    in.kind = f.kind;
    in.family = f.family;
    in.role = f.role;
    in.seatsInstalled = f.seatsInstalled;
    in.cabins = f.cabins;
    in.cargoLb = f.cargoLb;
    in.distanceNm = f.distanceNm;
    in.mlwLb = f.limits.mlwLb;
    in.fuelPriceCentsPer100Lb = f.fuelPriceCentsPer100Lb;
    in.cruiseSpeedKt = f.cruiseSpeedKt;
    in.fuelOnRecordLb = f.fuelOnRecordLb;
    in.leaseCentsPerHour = f.hourlyLeaseCents;
    if (f.plan) {
        in.planBlockS = f.plan->estBlockS;
        in.planRampFuelLb = f.plan->rampFuelLb;
    }
    return in;
}

bool nearMlw(const PlannedFlightView& f) {
    return f.plan && f.limits.mlwLb > 0 && f.plan->estLandingWeightLb * 100 >= 95LL * f.limits.mlwLb;
}

}  // namespace blocktime
