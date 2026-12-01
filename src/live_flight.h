// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The flight on show on Live, once (review 3.3, D-301): the planned view, its times and phase, how far along the route
// it is, the plan's timeline, the pre-flight log and the predictions. RecorderBridge owns one and feeds it before it
// signals, so every model that reads it sees the same flight, whatever order they were built in. Plain C++, so it's
// tested without Qt; the replay window's bridge has its own.

#pragma once

#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "block_detector.h"
#include "planned_flight.h"
#include "predictions.h"
#include "preflight_log.h"
#include "route_progress.h"
#include "sim_vars.h"

namespace blocktime {

class LiveFlight {
public:
    // A different flight (origin, destination, number, planning time, plan request id and route size) starts over and
    // returns true. nullopt keeps the flight held: settling and the summary. settledBefore marks a summary read from the
    // database at startup, whose block events this run never saw: its whole route counts as flown.
    bool setFlight(std::optional<PlannedFlightView> view, bool settledBefore = false);
    // Airborne, the route progress follows the sample, and the predictions run on its time.
    void onSample(const TelemetrySample& s, TimePoint at);
    void onBlockEvent(const BlockEvent& e);
    // phase_changed, liftoff and touchdown here; every event also goes to the pre-flight log, which takes what it needs.
    void onEvent(std::string_view type, const nlohmann::json& data);

    const std::optional<PlannedFlightView>& flight() const { return flight_; }
    // Goes up each time a different flight starts, so what a model draws for one flight can start over.
    int generation() const { return generation_; }
    bool settledBefore() const { return settledBefore_; }
    const std::string& phase() const { return phase_; }  // the last phase_changed code; "" before block out
    bool airborne() const { return airborne_; }          // from liftoff to block in
    // This flight's block out, while it's open or after its block in; nullopt before, or after an interruption.
    std::optional<TimePoint> blockOut() const { return blockOut_; }
    std::optional<TimePoint> liftoff() const { return liftoff_; }
    std::optional<TimePoint> touchdown() const { return touchdown_; }  // the touchdown event's time
    bool touchedDown() const { return touchedDown_; }  // a touchdown event since liftoff (its time may be missing)
    std::optional<TimePoint> blockIn() const { return blockIn_; }  // the brake set
    const std::string& blockInParking() const { return parking_; }
    std::optional<TimePoint> sampleAt() const { return sampleAt_; }  // the latest airborne sample's time
    double fuelLb() const { return fuelLb_; }
    const RouteProgress& progress() const { return progress_; }
    const PlanTimeline& timeline() const { return timeline_; }
    const PreFlightLog& preflight() const { return log_; }
    // From the plan's timeline; nothing without a flight or for a summary read at startup. Airborne the clock is the
    // latest sample's time, so the clock and the distance flown move together and a sim freeze holds the estimate.
    Predictions predictions(TimePoint now) const;

private:
    void restart();  // block out and interruptions: the times and the route start again

    std::optional<PlannedFlightView> flight_;
    std::string key_;
    int generation_ = 0;
    bool settledBefore_ = false;
    std::string phase_;
    bool airborne_ = false, touchedDown_ = false;
    std::optional<TimePoint> blockOut_, liftoff_, touchdown_, blockIn_, sampleAt_;
    std::string parking_;
    double fuelLb_ = 0;
    RouteProgress progress_{{}};
    PlanTimeline timeline_;
    PreFlightLog log_;
};

}  // namespace blocktime
