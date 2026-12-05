// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "journey_page.h"

#include <algorithm>

#include "layouts.h"
#include "planned_flight.h"
#include "ship_name.h"

namespace blocktime {

namespace {

// Every ship of the layout in the fleet (not returned), by number.
std::vector<LayoutShip> shipsOfLayout(db::Database& db, std::int64_t layoutId) {
    std::vector<LayoutShip> out;
    db::Statement q(db, "SELECT a.airplane_id, p.icao_code, COALESCE((SELECT j.name FROM journey j"
                        " WHERE j.airplane_id = a.airplane_id), ''), EXISTS (SELECT 1 FROM planned_flight pf"
                        " WHERE pf.airplane_id = a.airplane_id), a.awaiting_delivery"
                        " FROM airplane a JOIN airport p ON p.airport_id = a.location_airport_id"
                        " WHERE a.layout_id = ? AND a.returned_on IS NULL ORDER BY a.airplane_id");
    q.bind(1, layoutId);
    while (q.next()) {
        LayoutShip s;
        s.airplaneId = q.integer(0);
        s.label = shipLabel(s.airplaneId);
        s.airportIcao = q.text(1);
        s.journeyName = q.text(2);
        s.plannedFlight = q.integer(3) != 0;
        s.awaitingDelivery = q.integer(4) != 0;
        out.push_back(std::move(s));
    }
    return out;
}

// A connecting leg's chain has a flown leg before it (back to its start): its load is carried as flown.
bool chainFlownBefore(const JourneyView& j, std::size_t i, std::size_t start) {
    const std::size_t n = j.legs.size();
    for (std::size_t at = (i + n - 1) % n;; at = (at + n - 1) % n) {
        if (j.legs[at].flightId) return true;
        if (at == start) return false;
    }
}

}  // namespace

std::optional<JourneyPageFacts> journeyPageFacts(db::Database& db, const Catalog& catalog, const Rates& rates,
                                                 std::int64_t journeyId, int onTimeMin) {
    auto journey = loadJourney(db, journeyId);
    if (!journey) return std::nullopt;
    JourneyPageFacts f;
    f.journey = std::move(*journey);
    const JourneyView& j = f.journey;
    const std::size_t n = j.legs.size();
    f.flown.resize(n);
    f.toFly.resize(n);

    const CatalogType* type = catalog.type(j.typeCode);
    const auto layout = layoutId(db, j.layoutName);

    // Flown legs: the flight as Flights reads it, its plan facts and its measurements.
    const std::vector<LegMeasurement> measured = measureJourney(db, j, type ? type->groundMin : GroundMinutes{});
    for (std::size_t i = 0; i < n; ++i) {
        const JourneyLegView& leg = j.legs[i];
        if (!leg.flightId) continue;
        const auto m = std::find_if(measured.begin(), measured.end(),
                                    [&](const LegMeasurement& x) { return x.journeyLegId == leg.id; });
        auto flight = flightByLogId(db, leg.logFlightId);
        if (m == measured.end() || !flight) continue;
        FlownLeg fl;
        fl.measured = *m;
        fl.shipLabel = shipLabel(flight->airplaneId);
        fl.flight = std::move(*flight);
        fl.plan = flightPlanFacts(db, leg.logFlightId);
        // Thinned again for the whole loop's map: dozens of legs at Flights' 2,000 points each would be heavy (D-327).
        if (auto track = readFlightTrack(db, leg.logFlightId)) fl.track = thinTrack(track->points, kTrackToleranceM, 400);
        f.flown[i] = std::move(fl);
    }

    // Legs to fly: priced with the ship on the journey, else the layout at the type's lease rate. A layout with no
    // SimBrief profile has no limits: its seats, no cargo and no money.
    std::optional<FlightAirplane> airplane;
    if (j.airplaneId) airplane = loadFlightAirplane(db, *j.airplaneId);
    if (!airplane) airplane = layoutFlightAirplane(db, j.layoutName, type ? type->hourlyLeaseCents : 0);
    const bool priced = airplane.has_value();
    if (!airplane) {
        FlightAirplane bare;
        bare.layoutName = j.layoutName;
        bare.typeCode = j.typeCode;
        bare.family = j.family;
        bare.role = type ? type->role : "airliner";
        bare.cruiseSpeedKt = type ? type->cruiseSpeedKt : 0;
        if (layout) bare.cabins = layoutCabins(db, *layout);
        airplane = std::move(bare);
    }
    f.role = airplane->role;
    for (const Cabin& c : airplane->cabins) f.seatsInstalled += c.seats;
    for (std::size_t i = 0; i < n; ++i) {
        const JourneyLegView& leg = j.legs[i];
        if (leg.flightId) continue;
        LegToFly t;
        t.kind = journeyKind(airplane->role);
        std::size_t from = 0;
        t.loads = journeyLegLoads(db, *airplane, j, i, true, &from, nullptr).value_or(LoadRoll{});
        if (leg.connecting) {
            t.carriedFromLeg = from;
            t.carriedAsFlown = chainFlownBefore(j, i, from);
        }
        t.estimatedBlockHours = estimatedBlockHours(leg.distanceNm, airplane->cruiseSpeedKt);
        if (priced) {
            PriceInput in;  // as FlightDraft::preview builds it: no plan yet, so the estimate and no fuel
            in.kind = t.kind;
            in.family = airplane->family;
            in.role = airplane->role;
            in.seatsInstalled = f.seatsInstalled;
            in.cabins = t.loads.cabins;
            in.cargoLb = t.loads.cargoLb;
            in.distanceNm = leg.distanceNm;
            in.cruiseSpeedKt = airplane->cruiseSpeedKt;
            in.leaseCentsPerHour = airplane->hourlyLeaseCents;
            in.mlwLb = airplane->limits.mlwLb;
            in.fuelPriceCentsPer100Lb = rates.fuelPer100Lb;
            t.money = pricePreview(in, rates);
        }
        f.toFly[i] = std::move(t);
    }

    // Ships.
    if (layout) f.layoutShips = shipsOfLayout(db, *layout);
    for (const std::int64_t id : shipsThatCanFly(db, j)) {
        const auto s = std::find_if(f.layoutShips.begin(), f.layoutShips.end(),
                                    [&](const LayoutShip& x) { return x.airplaneId == id; });
        if (s != f.layoutShips.end()) f.canFly.push_back(*s);
    }

    // The rotation.
    if (j.state == JourneyState::Complete) {
        f.rotation = loadRotation(db, journeyId);
        for (const std::int64_t id : shipsThatCanJoin(db, journeyId)) {
            const auto s = std::find_if(f.layoutShips.begin(), f.layoutShips.end(),
                                        [&](const LayoutShip& x) { return x.airplaneId == id; });
            if (s != f.layoutShips.end()) f.canJoin.push_back(*s);
        }
    }
    f.history = rotationHistory(db, journeyId, onTimeMin);
    return f;
}

}  // namespace blocktime
