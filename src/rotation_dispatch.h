// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The dispatcher (docs/rotations.md "The dispatcher", D-329, D-337, D-338): a ship's frozen day from where it is and
// when it's ready. Back to back in loop order, each leg the journey flight's block time, each turn its measured ground
// time plus the slack, on a 5-minute grid; no passenger chain starts in the curfew (local at its origin); a freighter's
// day is 24 hours; held for spacing against the rotation's other ships; load sheets rolled per chain. Pure.

#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "loads.h"
#include "rotation_config.h"
#include "rotation_facts.h"

namespace blocktime {

using Instant = std::chrono::sys_seconds;

// A ship's time on the ground at an airport, for spacing (D-338).
struct GroundInterval {
    std::string icao;
    Instant from, to;
};

struct DayRequest {
    std::int64_t airplaneId = 0;
    Instant dispatchAt;                  // 5:30 local, a block in, or an assign or resume
    Instant readyAt;                     // when the ship can first push back
    std::size_t firstLeg = 0;            // index into facts.legs
    std::vector<GroundInterval> others;  // the rotation's other ships' frozen intervals
};

struct ScheduledLegPlan {
    std::size_t leg = 0;  // index into facts.legs
    Instant out, in;
    LoadRoll load;
};

// The ship's frozen day; empty when its first leg can't depart before the curfew.
std::vector<ScheduledLegPlan> planDay(const RotationFacts& facts, const RotationConfig& config,
                                      const DayRequest& request);

// A planned day's ground intervals: the first departure as an instant (overnights don't count), each turn from
// arrival to departure, the last arrival held for its next turn (ground time plus slack).
std::vector<GroundInterval> groundIntervals(const RotationFacts& facts, const RotationConfig& config,
                                            const std::vector<ScheduledLegPlan>& day);

// True when a passenger departure at `at` falls in the curfew, local in `zone` (D-337).
bool inCurfew(const RotationConfig& config, const std::string& zone, Instant at);

}  // namespace blocktime
