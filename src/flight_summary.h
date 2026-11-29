// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Flight Summary's numbers (docs/dispatch.md "The flight summary", D-235, D-263): the readouts over the map,
// each against the plan, and the progress card's hours toward the next slot. QML only draws these.

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "airline_queries.h"
#include "sqlite_db.h"

namespace blocktime {

// What the settled flight's plan said (flight_plan): its block time, SimBrief's taxi + enroute burn (nullopt when
// the stored OFP has no fuel.taxi) and the cruise altitude.
struct PlanFacts {
    long long estBlockS = 0;
    std::optional<int> burnLb;
    int cruiseAltitudeFt = 0;
};
std::optional<PlanFacts> flightPlanFacts(db::Database& db, std::string_view logFlightId);  // nullopt: no plan row

struct Readout {
    std::string label, value, unit, sub;
    bool over = false;  // used more than the plan: the sub line is amber
};

// BLOCK, FUEL USED and OUT · IN (local times, D-264). A sub line's plan part is left out when the plan doesn't say.
std::vector<Readout> summaryReadouts(const FlightView& f, const std::optional<PlanFacts>& plan,
                                     std::optional<double> distanceNm);

// Hours flown before and after the flight, toward the next slot (D-240).
struct Progress {
    double hoursBefore = 0, hoursAfter = 0, slotFromHours = 0, nextSlotHours = 0;
    int nextSlot = 0;
    bool allOpen = false;
};
Progress progressFor(double hoursBefore, double hoursAfter);
std::string progressHoursText(const Progress& p);  // "48.0 h flown"
std::string progressShareText(const Progress& p);  // "+1.8"
std::string progressSlotText(const Progress& p);   // "slot 7 at 50 h", "All 20 slots open"

}  // namespace blocktime
