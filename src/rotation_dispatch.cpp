// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "rotation_dispatch.h"

#include <algorithm>

#include "dates.h"
#include "journey_store.h"
#include "rotation_roll.h"

namespace blocktime {

using namespace std::chrono;

namespace {

constexpr auto kGrid = minutes(5);
constexpr std::size_t kMostLegs = 40;  // a freighter's day of very short legs; far above any real day

Instant roundUp(Instant t) {
    const auto rem = t.time_since_epoch() % kGrid;
    return rem == seconds(0) ? t : t + (kGrid - rem);
}

bool clash(const GroundInterval& a, const GroundInterval& b, minutes spacing) {
    return a.icao == b.icao && a.from < b.to + spacing && b.from < a.to + spacing;
}

bool clashes(const GroundInterval& mine, const std::vector<GroundInterval>& others, minutes spacing) {
    return std::any_of(others.begin(), others.end(), [&](const GroundInterval& o) { return clash(mine, o, spacing); });
}

seconds turn(const RotationLeg& next, const RotationConfig& config) {
    return seconds(next.groundBeforeS) + minutes(config.slackMin);
}

// The chain's lowest cargo, from leg i (a chain start) through its connecting legs (D-307).
int chainCargo(const RotationFacts& facts, std::size_t i) {
    const std::size_t n = facts.legs.size();
    int lowest = facts.legs[i].cargoFlownLb;
    for (std::size_t k = 1; k < n && facts.legs[(i + k) % n].connecting; ++k) {
        lowest = std::min(lowest, facts.legs[(i + k) % n].cargoFlownLb);
    }
    return lowest;
}

LoadRoll rollLoad(const RotationFacts& facts, std::int64_t airplaneId, std::size_t i, Instant out) {
    const RotationLeg& leg = facts.legs[i];
    const FlightKind kind = journeyKind(facts.role);
    const int hour = localHour(leg.originZone, out).value_or(12);
    const Roll roll = seededRoll("load", airplaneId, leg.journeyLegId, out);
    LoadRoll load = rollLoads(facts.layout.cabins, facts.layout.holds, facts.layout.limits, kind, facts.family,
                              isDaytime(hour), roll);
    for (CabinLoad& c : load.cabins) {  // never above what the journey flight carried (D-337)
        const auto flown = std::find_if(leg.cabinsFlown.begin(), leg.cabinsFlown.end(),
                                        [&](const CabinLoad& f) { return f.cabinClass == c.cabinClass; });
        c.passengers = std::min(c.passengers, flown != leg.cabinsFlown.end() ? flown->passengers : 0);
    }
    const bool cargoFlies = kind == FlightKind::Cargo || (kind == FlightKind::Passenger && facts.bellyCargo);
    load.cargoLb = cargoFlies ? std::min(load.cargoLb, chainCargo(facts, i)) : 0;
    return load;
}

}  // namespace

bool inCurfew(const RotationConfig& config, const std::string& zone, Instant at) {
    const int minute = localMinuteOfDay(zone, at).value_or(12 * 60);
    return minute >= config.curfewHour * 60 || minute < config.dispatchHour * 60 + config.dispatchMinute;
}

std::vector<ScheduledLegPlan> planDay(const RotationFacts& facts, const RotationConfig& config,
                                      const DayRequest& request) {
    std::vector<ScheduledLegPlan> day;
    const std::size_t n = facts.legs.size();
    if (n == 0) return day;
    const bool freighter = facts.role == "freighter";
    const Instant dayEnd = request.dispatchAt + hours(24);
    const minutes spacing(config.spacingMin);
    std::size_t i = request.firstLeg % n;
    while (day.size() < kMostLegs) {
        const RotationLeg& leg = facts.legs[i];
        const RotationLeg& next = facts.legs[(i + 1) % n];
        const bool continuesChain = leg.connecting && !day.empty();
        Instant out = day.empty() ? std::max(request.readyAt, request.dispatchAt)
                                  : day.back().in + seconds(leg.groundBeforeS) + minutes(config.slackMin);
        out = roundUp(out);
        // Spacing: held at the origin until both ends are clear of the other ships (D-338).
        const Instant limit = out + hours(24);
        for (; out < limit; out += kGrid) {
            const GroundInterval origin{leg.originIcao, day.empty() ? out : day.back().in, out};
            const Instant in = out + seconds(leg.measured.blockS);
            const GroundInterval destination{leg.destinationIcao, in, in + turn(next, config)};
            if (!clashes(origin, request.others, spacing) && !clashes(destination, request.others, spacing)) break;
        }
        if (!continuesChain) {
            if (freighter ? out >= dayEnd : inCurfew(config, leg.originZone, out)) break;
        }
        ScheduledLegPlan p;
        p.leg = i;
        p.out = out;
        p.in = out + seconds(leg.measured.blockS);
        p.load = continuesChain ? day.back().load : rollLoad(facts, request.airplaneId, i, out);
        day.push_back(std::move(p));
        i = (i + 1) % n;
    }
    return day;
}

std::vector<GroundInterval> groundIntervals(const RotationFacts& facts, const RotationConfig& config,
                                            const std::vector<ScheduledLegPlan>& day) {
    std::vector<GroundInterval> out;
    const std::size_t n = facts.legs.size();
    for (std::size_t k = 0; k < day.size(); ++k) {
        const RotationLeg& leg = facts.legs[day[k].leg];
        if (k == 0) out.push_back({leg.originIcao, day[k].out, day[k].out});
        const Instant until = k + 1 < day.size() ? day[k + 1].out : day[k].in + turn(facts.legs[(day[k].leg + 1) % n], config);
        out.push_back({leg.destinationIcao, day[k].in, until});
    }
    return out;
}

}  // namespace blocktime
