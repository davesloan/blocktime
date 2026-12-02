// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A ship's name (docs/ships.md, D-304): BlockTime names its airplanes by their airplane_id, never by a registration.
// "Ship 4 (737-800 Economy)" in full; "Ship 4" where the layout is already on screen. Nothing is stored.

#pragma once

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

namespace blocktime {

inline std::string shipLabel(std::int64_t airplaneId) { return std::format("Ship {}", airplaneId); }

inline std::string shipName(std::int64_t airplaneId, std::string_view layoutName) {
    return std::format("Ship {} ({})", airplaneId, layoutName);
}

}  // namespace blocktime
