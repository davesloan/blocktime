// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A rotation's history for its page (docs/rotations.md "Screens", D-338): the settled background legs by Dave's local
// day of block in, newest day first, each day's legs in the order flown, with on-time counts and money. Reads only.

#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "local_time.h"
#include "money.h"
#include "sqlite_db.h"

namespace blocktime {

struct HistoryLeg {
    std::string flightNumber, originIcao, destinationIcao;
    std::string scheduledIn, blockOut, blockIn;  // UTC instants
    std::string shipLabel;                       // "Ship 3"
    bool onTime = false;                         // parked within onTimeMin of its schedule
    Cents netCents = 0;
};

struct HistoryDay {
    std::string date;  // the local day, "2026-12-04"
    std::vector<HistoryLeg> legs;
    int onTime = 0;
    Cents netCents = 0;
};

std::vector<HistoryDay> rotationHistory(db::Database& db, std::int64_t journeyId, int onTimeMin,
                                        const std::chrono::time_zone* zone = displayZone());

}  // namespace blocktime
