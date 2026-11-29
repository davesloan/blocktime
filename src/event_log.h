// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Append-only JSON Lines event log (D-008, D-020), one file per flight from 0.19.0 (D-237, D-253):
//   <dir>/flights/flight-YYYY-MM-DDTHHMMSSZ[-pN].jsonl   from a flight_accepted line to its flight_finished
//   <dir>/between/between-YYYY-MM-DD.jsonl              every line outside a flight, one file per UTC day
// (flight_logs.h). Each line: {"ts":"2026-11-21T14:03:07.123Z","type":"...","data":{...}}
// Every line is flushed before write() returns, and is written before anything else sees the event. The routing goes
// by the line's type, so the single writer can't drop a line between two files.

#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace blocktime {

class EventLog {
public:
    // Reopens the newest flight file when its last line isn't flight_finished: the flight goes on (a restart between
    // Start Recording and block out, or a crash mid-flight).
    explicit EventLog(std::filesystem::path dir);

    // Appends one event. Returns false if the line could not be written (also reported on stderr); the routing is then
    // as it was, so the outbox's retry (D-049) does a file switch when it succeeds.
    //   flight_accepted: ends an open flight with a flight_finished {reason "next_start"}, then opens a new flight
    //     file named for this line's time and data.planned_flight_id. With data.at_block_out (Start Recording forgotten,
    //     D-250), the file first gets leadInLines(), so the flight's pre-flight is part of it (D-253).
    //   flight_finished: written to the open flight's file, which then closes.
    //   anything else: the open flight's file, or the day's between-flights file.
    bool write(std::string_view type, const nlohmann::json& data = nlohmann::json::object());

    bool inFlight() const { return inFlight_; }
    const std::filesystem::path& currentPath() const { return path_; }  // where the last line went
    const std::filesystem::path& dir() const { return dir_; }

    // Default directory: dataDir()\events, %LOCALAPPDATA%\BlockTime\events unless the app chose another (D-226)
    static std::filesystem::path defaultDir();

private:
    bool openFile(const std::filesystem::path& file);
    bool writeLine(const std::string& text);
    bool beginFlight(const std::string& ts, const nlohmann::json& data);

    std::filesystem::path dir_;
    std::filesystem::path path_;  // the open file
    std::ofstream out_;
    bool inFlight_ = false;
    std::optional<std::int64_t> plannedFlightId_;  // the open flight's, from its file name
    std::string lastFlightId_;                     // the last flight_id written since it opened ("" after a reopen)
};

// UTC timestamp, ISO-8601 with milliseconds (truncated), e.g. 2026-11-21T14:03:07.123Z
std::string formatUtc(std::chrono::system_clock::time_point t);
// formatUtc's inverse: "2026-11-24T23:53:16.837Z", milliseconds optional. nullopt for anything else.
std::optional<std::chrono::system_clock::time_point> parseUtc(std::string_view iso);

// formatUtc() of the current time.
std::string utcTimestamp();

// The between-flights lines a flight accepted at block out starts with (D-253): raw text, oldest first, every line of
// the between-flights files written at or after the newest flight file's last line (all of them when there are no
// flight files). Lines without a readable ts are left out.
std::vector<std::string> leadInLines(const std::filesystem::path& eventsDir);

}  // namespace blocktime
