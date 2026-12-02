// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The pilot logbook (D-293, D-299): flights, hours and average block time by family and in total, and the longest
// flight, over every flight Dave flew himself (each `flight` row, deliveries included). Read-only.

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "sqlite_db.h"

namespace blocktime {

struct LogbookRow {
    std::string family;  // "737", "777", or "" for the total
    int flights = 0;
    std::int64_t blockSeconds = 0;
};

struct LongestFlight {
    std::string originIcao, arrivalIcao /* where it parked */, typeCode;
    std::int64_t airplaneId = 0;  // the ship (D-304)
    std::string layoutName;
    std::int64_t blockSeconds = 0;
};

struct Logbook {
    std::vector<LogbookRow> families;      // always "737" then "777"
    LogbookRow total;
    std::optional<LongestFlight> longest;  // nullopt with no flights
};

// nullopt if a read failed.
std::optional<Logbook> readLogbook(db::Database& db);
// Both families at zero, no longest.
Logbook emptyLogbook();

// Hours in tenths: 42195 → "11.7".
std::string logbookHours(std::int64_t seconds);
// h:mm, minutes rounded to the nearest: 7143 → "1:59".
std::string logbookBlockTime(std::int64_t seconds);
// The row's average block (integer seconds per flight, then logbookBlockTime); "—" with no flights.
std::string logbookAverage(const LogbookRow& row);

}  // namespace blocktime
