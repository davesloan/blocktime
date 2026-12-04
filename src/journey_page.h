// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey's page (milestone 19c, docs/journeys.md "Screens", D-314): everything it shows, read in one go. Each
// flown leg's flight, plan facts and measurements; each leg still to fly at full load (or its chain's load as flown)
// with its money preview; and the ships of the layout, those that can start or resume it first. Reads only.

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "airline_queries.h"
#include "catalog.h"
#include "flight_summary.h"
#include "flight_track.h"
#include "journey_measure.h"
#include "journey_store.h"
#include "loads.h"
#include "rates.h"
#include "pricing.h"
#include "sqlite_db.h"

namespace blocktime {

struct FlownLeg {
    LegMeasurement measured;
    FlightView flight;
    std::optional<PlanFacts> plan;  // nullopt: the flight has no plan row
    std::string shipLabel;          // "Ship 4"
    std::vector<TrackPoint> track;  // the stored track, thinned for the whole journey's map; empty when none (D-327)
};

struct LegToFly {
    FlightKind kind = FlightKind::Passenger;
    LoadRoll loads;
    std::optional<std::size_t> carriedFromLeg;  // a connecting leg: its chain start
    bool carriedAsFlown = false;                // the chain's load as flown, not a full load
    double estimatedBlockHours = 0;
    std::optional<Preview> money;  // nullopt: the layout has no SimBrief profile
};

struct LayoutShip {
    std::int64_t airplaneId = 0;
    std::string label, airportIcao, journeyName;  // journeyName "" when on none
    bool plannedFlight = false, awaitingDelivery = false;
};

struct JourneyPageFacts {
    JourneyView journey;
    std::vector<std::optional<FlownLeg>> flown;  // per leg, by seq
    std::vector<std::optional<LegToFly>> toFly;  // per leg, by seq
    std::vector<LayoutShip> canFly;              // shipsThatCanFly, labelled
    std::vector<LayoutShip> layoutShips;         // every ship of the layout in the fleet, by number
    std::string role;                            // the type's: "airliner", "executive", "freighter"
    int seatsInstalled = 0;
};

// nullopt if the journey doesn't exist. Reads only.
std::optional<JourneyPageFacts> journeyPageFacts(db::Database& db, const Catalog& catalog, const Rates& rates,
                                                 std::int64_t journeyId);

}  // namespace blocktime
