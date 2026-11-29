// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The recorded flights in tests/data (one events folder each, with its flight file under flights/, D-237) and a helper
// that writes a flight file by hand.

#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <optional>
#include <string>

#include "event_log.h"
#include "flight_logs.h"

namespace blocktime::test {

inline const std::filesystem::path kKlasKsanDir = BLOCKTIME_SOURCE_DIR "/tests/data/flight-klas-ksan";
inline const std::filesystem::path kKsanKsjcDir = BLOCKTIME_SOURCE_DIR "/tests/data/flight-ksan-ksjc";
inline const std::filesystem::path kKbfiKpdxDir = BLOCKTIME_SOURCE_DIR "/tests/data/flight-kbfi-kpdx";

// The one flight file of a recorded flight's events folder.
inline std::filesystem::path fixtureLog(const std::filesystem::path& eventsDir) {
    const auto files = flightLogFiles(eventsDir);
    return files.empty() ? std::filesystem::path() : files.front().path;
}

// Writes eventsDir/flights/<name for startedIso and plannedFlightId> with the lines, each on its own line, then
// `tail` with no newline (a torn last line) when given. Returns its path.
inline std::filesystem::path writeFlightFile(const std::filesystem::path& eventsDir, const char* startedIso,
                                             std::optional<std::int64_t> plannedFlightId,
                                             std::initializer_list<std::string> lines, const std::string& tail = "") {
    std::filesystem::create_directories(flightsDir(eventsDir));
    const auto file = flightsDir(eventsDir) / flightLogName(*parseUtc(startedIso), plannedFlightId);
    std::ofstream out(file, std::ios::binary);
    for (const std::string& l : lines) out << l << "\n";
    out << tail;
    return file;
}

// Copies a recorded flight's file into destEventsDir/flights as planned flight `plannedFlightId` (its block_out and
// file name say 1). Returns the copy's path.
inline std::filesystem::path copyFixtureAs(const std::filesystem::path& srcEventsDir,
                                           const std::filesystem::path& destEventsDir, std::int64_t plannedFlightId) {
    const auto src = flightLogFiles(srcEventsDir).front();
    std::filesystem::create_directories(flightsDir(destEventsDir));
    const auto dest = flightsDir(destEventsDir) / flightLogName(src.started, plannedFlightId);
    std::ifstream in(src.path, std::ios::binary);
    std::ofstream out(dest, std::ios::binary);
    const std::string from = "\"planned_flight_id\":1";
    for (std::string l; std::getline(in, l);) {
        for (auto at = l.find(from); at != std::string::npos; at = l.find(from, at + 1)) {
            const auto next = at + from.size();
            if (next < l.size() && l[next] >= '0' && l[next] <= '9') continue;  // 12, not 1
            l.replace(at, from.size(), "\"planned_flight_id\":" + std::to_string(plannedFlightId));
        }
        out << l << "\n";
    }
    return dest;
}

}  // namespace blocktime::test
