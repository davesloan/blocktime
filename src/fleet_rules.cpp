// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fleet_rules.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <utility>

namespace blocktime {

std::vector<std::string> missingFields(const SimbriefReading& r) {
    std::vector<std::string> out;
    const auto text = [&](const std::string& value, const char* label) {
        if (value.empty()) out.push_back(label);
    };
    const auto number = [&](const std::optional<int>& value, const char* label) {
        if (!value) out.push_back(label);
    };
    text(r.internalId, "Internal ID");
    text(r.baseType, "Base Type");
    number(r.maxPassengers, "Max Passengers");
    number(r.passengerWeightLb, "Passenger Weight");
    number(r.bagWeightLb, "Baggage Weight");
    number(r.emptyWeightLb, "Empty Weight");
    number(r.mzfwLb, "Max Zero Fuel Weight");
    number(r.mtowLb, "Max Takeoff Weight");
    number(r.mlwLb, "Max Landing Weight");
    number(r.maxFuelLb, "Max Fuel Capacity");
    number(r.maxCargoLb, "Max Cargo Weight");
    number(r.minRunwayFt, "Min Runway");
    return out;
}

std::vector<std::string> zeroFields(const SimbriefReading& r) {
    std::vector<std::string> out;
    const auto positive = [&](const std::optional<int>& value, const char* label) {
        if (value && *value <= 0) out.push_back(label);
    };
    positive(r.passengerWeightLb, "Passenger Weight");
    positive(r.emptyWeightLb, "Empty Weight");
    positive(r.mzfwLb, "Max Zero Fuel Weight");
    positive(r.mtowLb, "Max Takeoff Weight");
    positive(r.mlwLb, "Max Landing Weight");
    positive(r.maxFuelLb, "Max Fuel Capacity");
    positive(r.maxCargoLb, "Max Cargo Weight");
    positive(r.minRunwayFt, "Min Runway");
    return out;
}

std::vector<Hold> holdsForMaxCargo(const std::vector<Hold>& layoutHolds, int maxCargoLb) {
    std::int64_t shares = 0;
    for (const Hold& h : layoutHolds) shares += h.maxLb;
    std::vector<Hold> out = layoutHolds;
    if (out.empty() || shares <= 0) return out;
    int given = 0;
    for (std::size_t i = 0; i + 1 < out.size(); ++i) {
        out[i].maxLb = static_cast<int>(static_cast<std::int64_t>(maxCargoLb) * layoutHolds[i].maxLb / shares);
        given += out[i].maxLb;
    }
    out.back().maxLb = maxCargoLb - given;
    return out;
}

}  // namespace blocktime
