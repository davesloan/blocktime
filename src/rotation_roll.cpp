// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "rotation_roll.h"

#include <format>
#include <string>

namespace blocktime {

Roll seededRoll(std::string_view purpose, std::int64_t airplaneId, std::int64_t journeyLegId,
                std::chrono::sys_seconds scheduledOut) {
    const std::string key =
        std::format("{}|{}|{}|{}", purpose, airplaneId, journeyLegId, scheduledOut.time_since_epoch().count());
    std::uint64_t state = 14695981039346656037ull;  // FNV-1a 64
    for (const char c : key) {
        state ^= static_cast<unsigned char>(c);
        state *= 1099511628211ull;
    }
    return [state]() mutable {
        state += 0x9E3779B97F4A7C15ull;  // splitmix64
        std::uint64_t z = state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        return static_cast<double>(z >> 11) * 0x1.0p-53;
    };
}

}  // namespace blocktime
