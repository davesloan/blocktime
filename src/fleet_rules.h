// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The fleet's rules as plain logic (docs/fleet.md, milestone 15b): what a SimBrief airframe screenshot gave, which
// catalog layouts it can be and the hold maximums from SimBrief's Max Cargo. No database here; leasing.h writes the
// results.

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "catalog.h"
#include "dates.h"
#include "money.h"
#include "pricing.h"
#include "rates.h"

namespace blocktime {

// The values read from an airplane's SimBrief airframe page (D-242). An empty string or nullopt was not read.
struct SimbriefReading {
    std::string internalId;    // Internal ID: the SimBrief airframe ID
    std::string baseType;      // Base Type ("B738", "BBJ2")
    std::string weightUnits;   // "LBS"; anything else is refused when it's read
    std::optional<int> maxPassengers, passengerWeightLb, bagWeightLb, emptyWeightLb, mzfwLb, mtowLb, mlwLb, maxFuelLb,
        maxCargoLb, minRunwayFt;
};

// The SimBrief labels of the values a lease needs that weren't read, in the form's order. BlockTime doesn't read the
// registration or Fin Number (D-305): the profile's registration is the livery's, and ships are numbered.
std::vector<std::string> missingFields(const SimbriefReading& reading);
// The SimBrief labels of read values that must be more than 0 but aren't (the weights other than bags, and the
// runway). Max Passengers and Baggage Weight may be 0 (a freighter, no bags).
std::vector<std::string> zeroFields(const SimbriefReading& reading);

// The airplane's holds: SimBrief's Max Cargo split in the layout's shares (each hold's maxLb), each rounded down to
// whole pounds with the remainder to the last hold (D-246). The ratios are kept.
std::vector<Hold> holdsForMaxCargo(const std::vector<Hold>& layoutHolds, int maxCargoLb);

}  // namespace blocktime
