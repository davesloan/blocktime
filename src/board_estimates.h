// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Flight Board's estimates (docs/rotations.md "The Flight Board", D-340 call 7): each leg still to fly departs at
// the later of its schedule and the previous arrival plus its measured ground time, and takes its scheduled block.
// Pure.

#pragma once

#include <chrono>
#include <optional>
#include <vector>

namespace blocktime {

struct EstimateIn {
    std::chrono::sys_seconds scheduledOut, scheduledIn;
    int groundBeforeS = 0;
};
struct EstimateOut {
    std::chrono::sys_seconds out, in;
};

// `freeAt`: the known or estimated block in before the first leg; nullopt after a night (departs on schedule).
std::vector<EstimateOut> estimateLegs(std::optional<std::chrono::sys_seconds> freeAt,
                                      const std::vector<EstimateIn>& legs);

}  // namespace blocktime
