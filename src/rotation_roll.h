// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Rotations' dice (D-330, D-338): every roll is seeded from what it's for, the ship, the leg and its scheduled
// departure, so a catch-up interrupted and run again comes out the same. splitmix64 seeded with FNV-1a 64 of the key;
// no std:: distributions, whose output differs between standard libraries.

#pragma once

#include <chrono>
#include <cstdint>
#include <string_view>

#include "loads.h"

namespace blocktime {

// A uniform value in [0, 1) each call, from "<purpose>|<airplaneId>|<journeyLegId>|<scheduledOut seconds>".
Roll seededRoll(std::string_view purpose, std::int64_t airplaneId, std::int64_t journeyLegId,
                std::chrono::sys_seconds scheduledOut);

}  // namespace blocktime
