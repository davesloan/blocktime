// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The event log's folders from 0.19.0 (D-237, D-259):
//   <events>/flights/flight-YYYY-MM-DDTHHMMSSZ[-pN].jsonl   one flight, from its flight_accepted to its flight_finished
//   <events>/between/between-YYYY-MM-DD.jsonl              the lines outside a flight, one file per UTC day
//   <events>/events-YYYY-MM-DD.jsonl                       the daily logs before 0.19.0: kept, never written again
// The flight file's name holds the time of its first line and the planned flight's id when there is one. Read-only
// helpers; EventLog writes the files.

#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "log_line.h"

namespace blocktime {

using Time = std::chrono::system_clock::time_point;

struct FlightLogFile {
    std::filesystem::path path;
    Time started;                                 // from the name, to the second
    std::optional<std::int64_t> plannedFlightId;  // the -pN suffix
};

std::filesystem::path flightsDir(const std::filesystem::path& eventsDir);  // eventsDir / "flights"
std::filesystem::path betweenDir(const std::filesystem::path& eventsDir);  // eventsDir / "between"

// "flight-2026-11-28T140307Z-p12.jsonl"; without an id "flight-2026-11-28T140307Z.jsonl".
std::string flightLogName(Time started, std::optional<std::int64_t> plannedFlightId);
// "between-2026-11-28.jsonl" for "2026-11-28".
std::string betweenLogName(std::string_view utcDate);
// A flight file's name read back; nullopt for any other name.
std::optional<FlightLogFile> parseFlightLogName(const std::filesystem::path& file);

// The flight files, oldest first. Empty if the folder is missing.
std::vector<FlightLogFile> flightLogFiles(const std::filesystem::path& eventsDir);
// The between-flights files, oldest first.
std::vector<std::filesystem::path> betweenLogFiles(const std::filesystem::path& eventsDir);

// The flight's file: the newest started no later than kStartedAfterRelease after the flight id's time (its brake
// release) whose text has that flight's block_out line. nullopt if none.
inline constexpr std::chrono::hours kStartedAfterRelease{1};
std::optional<FlightLogFile> flightLogFor(const std::filesystem::path& eventsDir, std::string_view logFlightId);
// The planned flight's file: the newest with this planned flight id started at or after plannedAt (ids come back
// after a delete). nullopt if none.
std::optional<FlightLogFile> flightLogForPlanned(const std::filesystem::path& eventsDir, std::int64_t plannedFlightId,
                                                 std::string_view plannedAt);

// The file's last line that parses as {"ts","type","data"}; nullopt if none (a torn last line is skipped, D-036).
std::optional<LogLine> lastLogLine(const std::filesystem::path& file);

// True while Dave is recording (D-330): the newest flight file's last line isn't flight_finished. False with no
// flight files.
bool recordingOpen(const std::filesystem::path& eventsDir);

}  // namespace blocktime
