// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "rotation_timeline.h"

#include <algorithm>
#include <cmath>

namespace blocktime {

using namespace std::chrono;

namespace {

double between(const Roll& roll, double low, double high) { return low + (high - low) * roll(); }

seconds secs(double s) { return seconds(std::llround(s)); }

}  // namespace

LegTimeline rollTimeline(const RotationLeg& leg, const RotationConfig& config, sys_seconds scheduledOut,
                         sys_seconds readyAt, TaxiBase taxi, int fuelOnBoardLb, const Roll& roll) {
    const bool longTaxi = roll() < config.taxiOutLongChance;
    const double outMin = longTaxi ? between(roll, config.taxiOutLongMinMin, config.taxiOutLongMaxMin)
                                   : between(roll, -config.taxiOutMinusMin, config.taxiOutPlusMin);
    const double journeyAirS = std::max(1, leg.measured.blockS - leg.landingToInS - leg.outToTakeoffS);
    const double airS = journeyAirS * (1.0 + between(roll, -config.airborneShare, config.airborneShare));
    const double inMin = between(roll, -config.taxiInMinusMin, config.taxiInPlusMin);
    const double taxiOutS = std::max(60.0, taxi.outS + outMin * 60);
    const double taxiInS = std::max(60.0, taxi.inS + inMin * 60);

    LegTimeline t;
    t.blockOut = std::max(scheduledOut, readyAt);
    t.takeoff = t.blockOut + secs(taxiOutS);
    t.landing = t.takeoff + secs(airS);
    t.blockIn = t.landing + secs(taxiInS);

    // Each journey phase keeps its share of its segment: block out to takeoff, takeoff to the last landing, landing
    // to block in (D-338).
    const int landingAt = leg.measured.blockS - leg.landingToInS;
    for (const PhaseOffset& p : leg.phases) {
        sys_seconds when;
        if (p.offsetS <= leg.outToTakeoffS) {
            const double share = leg.outToTakeoffS > 0 ? static_cast<double>(p.offsetS) / leg.outToTakeoffS : 0;
            when = t.blockOut + secs(share * static_cast<double>((t.takeoff - t.blockOut).count()));
        } else if (p.offsetS <= landingAt) {
            const double share = static_cast<double>(p.offsetS - leg.outToTakeoffS) / journeyAirS;
            when = t.takeoff + secs(share * static_cast<double>((t.landing - t.takeoff).count()));
        } else {
            const double share =
                leg.landingToInS > 0 ? std::min(1.0, static_cast<double>(p.offsetS - landingAt) / leg.landingToInS)
                                     : 1.0;
            when = t.landing + secs(share * static_cast<double>((t.blockIn - t.landing).count()));
        }
        t.phases.emplace_back(p.phase, when);
    }

    t.fuelOnRecordLb = fuelOnBoardLb;
    t.fuelOutLb = std::max(fuelOnBoardLb, leg.fuelOutLb);
    const double used = leg.measured.fuelUsedLb * static_cast<double>((t.landing - t.takeoff).count()) / journeyAirS;
    t.fuelInLb = std::max(0, t.fuelOutLb - static_cast<int>(std::lround(used)));
    return t;
}

int rollGroundS(const RotationLeg& next, const RotationConfig& config, bool afterLanding, const Roll& roll) {
    const auto vary = [&](double minutes) {
        const double d = between(roll, -config.groundServiceMin, config.groundServiceMin);
        return minutes > 0 ? std::max(0.0, minutes + d) : 0.0;
    };
    const LegMeasurement& m = next.measured;
    const double deboarding = vary(m.deboardingBefore.minutes);
    const double catering = vary(m.catering.minutes), refuelling = vary(m.refuelling.minutes);
    const double boarding = vary(m.boarding.minutes);
    const double total = (afterLanding ? deboarding : 0.0) + std::max(catering, refuelling) + boarding;
    return static_cast<int>(std::lround(total * 60));
}

}  // namespace blocktime
