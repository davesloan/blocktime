// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "rotation_facts.h"

#include <algorithm>
#include <cmath>

#include "journey_store.h"

namespace blocktime {

namespace {

std::string zoneOf(db::Database& db, const std::string& icao) {
    db::Statement q(db, "SELECT time_zone FROM airport WHERE icao_code = ?");
    q.bind(1, icao);
    return q.next() ? q.text(0) : std::string();
}

int seconds(double minutes) { return static_cast<int>(std::lround(minutes * 60)); }

void readFlight(db::Database& db, std::int64_t flightId, RotationLeg& leg) {
    db::Statement f(db, "SELECT fuel_out_lb, cargo_lb, COALESCE(origin_parking, ''), COALESCE(arrival_parking, '')"
                        " FROM flight WHERE flight_id = ?");
    f.bind(1, flightId);
    if (f.next()) {
        leg.fuelOutLb = static_cast<int>(f.integer(0));
        leg.cargoFlownLb = static_cast<int>(f.integer(1));
        leg.originParking = f.text(2);
        leg.arrivalParking = f.text(3);
    }
    db::Statement c(db, "SELECT cabin_class, passengers FROM flight_cabin WHERE flight_id = ? ORDER BY cabin_class");
    c.bind(1, flightId);
    while (c.next()) leg.cabinsFlown.push_back({c.text(0), static_cast<int>(c.integer(1))});
    db::Statement p(db, "SELECT p.phase, CAST(unixepoch(p.started_at) - unixepoch(f.block_out_at) AS INTEGER)"
                        " FROM flight_phase p JOIN flight f USING (flight_id) WHERE p.flight_id = ? ORDER BY p.seq");
    p.bind(1, flightId);
    while (p.next()) leg.phases.push_back({p.text(0), static_cast<int>(p.integer(1))});
    const auto first = std::find_if(leg.phases.begin(), leg.phases.end(),
                                    [](const PhaseOffset& x) { return x.phase == "takeoff"; });
    const auto last = std::find_if(leg.phases.rbegin(), leg.phases.rend(),
                                   [](const PhaseOffset& x) { return x.phase == "landing"; });
    leg.outToTakeoffS = first != leg.phases.end() ? first->offsetS : 0;
    leg.landingToInS = last != leg.phases.rend() ? leg.measured.blockS - last->offsetS : 0;
}

}  // namespace

std::optional<RotationFacts> rotationFacts(db::Database& db, const Catalog& catalog, std::int64_t journeyId) {
    const auto j = loadJourney(db, journeyId);
    if (!j || j->state != JourneyState::Complete) return std::nullopt;
    const CatalogType* type = catalog.type(j->typeCode);
    const auto layout = layoutFlightAirplane(db, j->layoutName, type ? type->hourlyLeaseCents : 0);
    if (!layout) return std::nullopt;
    RotationFacts f;
    f.journeyId = journeyId;
    f.name = j->name;
    f.family = j->family;
    f.role = layout->role;
    f.layout = *layout;
    db::Statement b(db, "SELECT belly_cargo FROM journey WHERE journey_id = ?");
    b.bind(1, journeyId);
    if (b.next()) f.bellyCargo = b.integer(0) != 0;
    const std::vector<LegMeasurement> measured = measureJourney(db, *j, type ? type->groundMin : GroundMinutes{});
    if (measured.size() != j->legs.size()) return std::nullopt;
    for (std::size_t i = 0; i < j->legs.size(); ++i) {
        const JourneyLegView& v = j->legs[i];
        RotationLeg leg;
        leg.journeyLegId = v.id;
        leg.seq = v.seq;
        leg.flightNumber = v.flightNumber;
        leg.originIcao = v.originIcao;
        leg.destinationIcao = v.destinationIcao;
        leg.originZone = zoneOf(db, v.originIcao);
        leg.destinationZone = zoneOf(db, v.destinationIcao);
        leg.distanceNm = v.distanceNm;
        leg.connecting = v.connecting;
        leg.measured = measured[i];
        readFlight(db, *v.flightId, leg);
        const LegMeasurement& m = leg.measured;
        const int service = seconds(std::max(m.catering.minutes, m.refuelling.minutes));
        leg.prepBeforeS = service + seconds(m.boarding.minutes);
        leg.groundBeforeS = leg.prepBeforeS + seconds(m.deboardingBefore.minutes);
        f.legs.push_back(std::move(leg));
    }
    return f;
}

}  // namespace blocktime
