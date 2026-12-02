// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey's measurements per flown leg (D-307, docs/journeys.md "Measurements, per leg"): read from the legs'
// flights, nothing stored again, with missing GSX services filled in from the other legs and marked as estimated.

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "catalog.h"
#include "sqlite_db.h"
#include "journey_store.h"

namespace blocktime {

struct ServiceMinutes {
    double minutes = 0;
    bool estimated = false;
};

struct LegMeasurement {
    std::int64_t journeyLegId = 0, flightId = 0;
    // Block out to block in; taxi out (taxi_out → takeoff), taxi in (taxi_in → arrived), airborne (takeoff → the first
    // landing). 0 when a phase is missing.
    int blockS = 0, taxiOutS = 0, taxiInS = 0, airborneS = 0;
    int fuelUsedLb = 0, fuelAddedLb = 0, cargoLb = 0, passengers = 0;
    double distanceNm = 0;
    ServiceMinutes deboardingBefore;  // the previous leg's (loop order); not expected before a connecting leg
    ServiceMinutes catering, refuelling, boarding;  // boarding not expected on a connecting leg
};

// One leg's raw service minutes (summed when a service ran twice); nullopt when it's missing.
struct LegServices {
    std::optional<double> deboardingBefore, catering, refuelling, boarding;
    int fuelAddedLb = 0;
    bool connecting = false;
};

// Index order of fillServiceGaps' arrays.
enum ServiceIndex : std::size_t { kDeboardingBefore = 0, kCatering = 1, kRefuelling = 2, kBoarding = 3 };

// Per leg: deboarding before, catering, refuelling, boarding. A missing boarding, deboarding or catering is the mean
// of the legs that have it (connecting legs neither need nor count for deboarding and boarding); a missing refuelling
// is this leg's fuel added at the mean refuelling rate (minutes per lb) of the legs with both; with nothing to go on,
// the type's fallback. A connecting leg's deboarding and boarding are 0 and not estimated, and so is a refuelling
// that added no fuel.
std::vector<std::array<ServiceMinutes, 4>> fillServiceGaps(const std::vector<LegServices>& legs,
                                                           const GroundMinutes& fallback);

// The flown legs' measurements, in leg order.
std::vector<LegMeasurement> measureJourney(db::Database& db, const JourneyView& journey, const GroundMinutes& fallback);

}  // namespace blocktime
