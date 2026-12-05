// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// rotations.yaml (D-338): the dispatcher's numbers (docs/rotations.md "The dispatcher"), the small variation every
// background leg rolls ("Delays and events"), and the admin fees only background legs pay (D-292, D-333). Copied by
// hand next to rates.yaml, like it; every key is required (D-099).

#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "pricing.h"

namespace blocktime {

// ADMIN FEES = (perBlockHour x block hours + perNm x distance) x a ramp from 1 at 0 h down to shareAtRampEnd at
// rampHours of Dave's flying, flat after (D-338).
struct AdminFeeRates {
    double perBlockHour = 0, perNm = 0, shareAtRampEnd = 1;
    bool operator==(const AdminFeeRates&) const = default;
};

struct RotationConfig {
    int dispatchHour = 5, dispatchMinute = 30;  // the ship's day starts then, local (D-337)
    int curfewHour = 23;                         // no passenger departure from then until the dispatch time
    int slackMin = 20, spacingMin = 30, onTimeMin = 15;
    // The small variation (minutes, or a share for airborne; D-334, D-338).
    double taxiOutMinusMin = 1, taxiOutPlusMin = 3;
    double taxiOutLongChance = 0.1, taxiOutLongMinMin = 10, taxiOutLongMaxMin = 20;
    double taxiInMinusMin = 2, taxiInPlusMin = 3;
    double airborneShare = 0.05;
    double groundServiceMin = 3;  // each service, either way
    // The shipped rotations.yaml's (tests/rotation_config_test.cpp keeps them equal).
    AdminFeeRates narrowbody{3435, 10.67, 0.9315}, widebody{6856, 19.63, 0.9655};
    double rampHours = 500;
    bool operator==(const RotationConfig&) const = default;
};

// nullopt with "rotations.yaml line <n>: missing <key>" (or "can't read <path>") in `error`.
std::optional<RotationConfig> readRotationConfig(const std::filesystem::path& file, std::string* error);
std::filesystem::path defaultRotationConfigFile();  // next to rates.yaml

// The ADMIN FEES cost line (category admin_fees), worked out as costLine does: the block hours x one rate per hour,
// the per-nm part folded into it ("1.8 h x $7,960"). `family` "737" uses the narrowbody rates, "777" the widebody.
// `hoursBefore` is Dave's hours before the leg's block in (D-338).
MoneyLine adminFeeLine(const RotationConfig& config, std::string_view family, double blockHours, double distanceNm,
                       double hoursBefore);

}  // namespace blocktime
