// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One flight's lines read back from its own log file (D-060, D-237), for the debrief (docs/debrief.md), settling and
// the replay: what the measurements and Claude's timeline are built from. Read-only.

#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "log_line.h"

namespace blocktime {

// Every line of the flight's file from its start to the flight's block_in line, in log order. A line with another
// flight's flight_id is dropped, lines that don't parse are skipped, and the file's flight_finished ends it (it's never
// one of the lines). Empty when the flight has no block_in in the file (interrupted, or not there). With
// `startAfterOtherFlights` the lines before another flight's block_in or flight_interrupted are dropped (the replay of a
// retry, which shouldn't open on the interrupted attempt). With `withBlockInInstant` the lines logged in the same
// instant after block_in come too: the recorder logs phase_changed arrived there (the replay, whose pill reaches
// Arrival; milestone 12).
std::vector<LogLine> loadFlightLines(const std::filesystem::path& flightFile, std::string_view logFlightId,
                                     bool startAfterOtherFlights = false, bool withBlockInInstant = false);
// loadFlightLines on the flight's file in `eventsDir` (flightLogFor). Empty if it has none.
std::vector<LogLine> loadFlightEvents(const std::filesystem::path& eventsDir, std::string_view logFlightId,
                                      bool startAfterOtherFlights = false, bool withBlockInInstant = false);

}  // namespace blocktime
