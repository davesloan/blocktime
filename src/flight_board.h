// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Flight Board (docs/rotations.md "Screens → The Flight Board", D-340): every rotation ship's row on Now, its
// day's legs still to fly on Later today and those flown on Earlier today, and the planes for the map. A read of
// milestone 21's tables and the journey flights' facts at one moment: each status comes from the stored timeline and
// the clock. Writes nothing.

#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "catalog.h"
#include "local_time.h"
#include "sqlite_db.h"

namespace blocktime {

enum class BoardTone { Plain, OnTime, Late, Dim };

// The board's columns, in order (cells).
enum BoardColumn : std::size_t { kShip, kFlight, kFrom, kTo, kGate, kDep, kArr, kStatus, kTime, kBoardColumns };

struct FlightBoardRow {
    std::string key;                               // Now: "ship:<airplaneId>"; Later/Earlier: "leg:<scheduledLegId>"
    std::int64_t airplaneId = 0, journeyId = 0;
    std::array<std::string, kBoardColumns> cells;  // SHIP FLIGHT FROM TO GATE DEP ARR STATUS TIME, unpadded
    BoardTone statusTone = BoardTone::Plain, timeTone = BoardTone::Plain;
    std::string rotation, layout;                  // "West Coast Hops", "737-800 Premium"
    bool operator==(const FlightBoardRow&) const = default;
};

struct BoardPlane {
    std::int64_t airplaneId = 0, journeyId = 0;
    double lat = 0, lon = 0, headingDeg = 0;
    bool airborne = false;
    std::string label;  // in the air "CCR 1306 · CRUISE FL350", at the gate "Ship 10 · CCR 1308 KOAK→KPDX"
};

struct BoardAirport {
    std::string icao;
    double lat = 0, lon = 0;
};

struct FlightBoard {
    std::vector<FlightBoardRow> now, later, earlier;
    int earlierOnTime = 0;
    std::vector<BoardPlane> planes;
    std::vector<BoardAirport> airports;  // every airport of a rotation with ships, by ICAO
};

// `airlineIcao` prefixes flight numbers ("CCR 1306"); `onTimeMin` is RotationConfig::onTimeMin.
FlightBoard flightBoard(db::Database& db, const Catalog& catalog, std::string_view airlineIcao,
                        std::chrono::sys_seconds now, int onTimeMin,
                        const std::chrono::time_zone* zone = displayZone());

}  // namespace blocktime
