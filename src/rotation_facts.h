// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a rotation's dispatcher and ships need from the journey Dave flew (docs/rotations.md, D-307, D-338): each
// leg's measured block, taxi, airborne and ground times, its load and fuel, its phases and gates, all read from the
// legs' flights. Nothing is stored again. Reads only.

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "catalog.h"
#include "journey_measure.h"
#include "loads.h"
#include "planned_flight.h"
#include "sqlite_db.h"

namespace blocktime {

struct PhaseOffset {
    std::string phase;
    int offsetS = 0;  // from the journey flight's block out
};

struct RotationLeg {
    std::int64_t journeyLegId = 0;
    int seq = 0;
    std::string flightNumber, originIcao, destinationIcao, originZone, destinationZone;
    double distanceNm = 0;
    bool connecting = false;
    LegMeasurement measured;              // block, airborne (takeoff to landing), fuel used, services filled
    int outToTakeoffS = 0;                // block out to the first takeoff
    int landingToInS = 0;                 // the last landing to block in
    int fuelOutLb = 0;                    // the journey flight's block-out fuel
    std::vector<CabinLoad> cabinsFlown;   // its passengers per cabin
    int cargoFlownLb = 0;
    std::vector<PhaseOffset> phases;      // its phase starts, in order
    std::string originParking, arrivalParking;  // its gates ("" when none)
    int groundBeforeS = 0;  // the measured turn before this leg: deboarding + max(catering, refuelling) + boarding
    int prepBeforeS = 0;    // the same without deboarding (after a night, or a ship that was idle)
};

struct RotationFacts {
    std::int64_t journeyId = 0;
    std::string name, family, role;
    bool bellyCargo = true;
    FlightAirplane layout;          // the layout flown by no ship in particular: cabins, holds, limits, cruise speed
    std::vector<RotationLeg> legs;  // by seq
};

// nullopt unless the journey is complete and its layout has a SimBrief profile.
std::optional<RotationFacts> rotationFacts(db::Database& db, const Catalog& catalog, std::int64_t journeyId);

}  // namespace blocktime
