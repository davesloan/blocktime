// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A background leg's timeline (docs/rotations.md "Ships and the engine", D-331, D-334, D-338), rolled once at
// departure and stored: taxi out near Dave's median with a long tail, the journey flight's time in the air give or
// take 5%, taxi in within minutes; the journey flight's phases mapped segment by segment onto it; its fuel. Pure.

#pragma once

#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "loads.h"
#include "rotation_config.h"
#include "rotation_facts.h"

namespace blocktime {

struct LegTimeline {
    std::chrono::sys_seconds blockOut, takeoff, landing, blockIn;
    std::vector<std::pair<std::string, std::chrono::sys_seconds>> phases;  // in the journey flight's order
    int fuelOnRecordLb = 0, fuelOutLb = 0, fuelInLb = 0;
};

// Dave's median taxi times (D-212), or the journey flight's where he has none.
struct TaxiBase {
    int outS = 0, inS = 0;
};

// readyAt: the previous arrival plus the varied ground time (or the day's ready time); the leg never pushes back
// before `scheduledOut`. Rolls in order: long taxi out?, taxi out, airborne, taxi in.
LegTimeline rollTimeline(const RotationLeg& leg, const RotationConfig& config, std::chrono::sys_seconds scheduledOut,
                         std::chrono::sys_seconds readyAt, TaxiBase taxi, int fuelOnBoardLb, const Roll& roll);

// The ground time before `next`, each measured service varied either way (never below 0; a service that took 0
// stays 0). `afterLanding` false leaves out deboarding (a ship that was idle). Rolls in order: deboarding, catering,
// refuelling, boarding.
int rollGroundS(const RotationLeg& next, const RotationConfig& config, bool afterLanding, const Roll& roll);

}  // namespace blocktime
