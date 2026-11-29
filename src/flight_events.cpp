// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "flight_events.h"

#include <fstream>
#include <optional>

#include "event_log.h"
#include "flight_logs.h"

namespace blocktime {

std::vector<LogLine> loadFlightLines(const std::filesystem::path& flightFile, std::string_view logFlightId,
                                     bool startAfterOtherFlights, bool withBlockInInstant) {
    std::vector<LogLine> flight;
    bool open = false;
    bool marked = false;  // a Start Recording marker came first: a retry starts after the attempt's end (D-236)
    std::optional<std::chrono::system_clock::time_point> blockedIn;  // withBlockInInstant: block in's instant
    std::ifstream in(flightFile, std::ios::binary);
    std::string text;
    while (std::getline(in, text)) {
        const auto j = nlohmann::json::parse(text, nullptr, false);
        if (!j.is_object() || !j.contains("ts") || !j["ts"].is_string() || !j.contains("type")) continue;
        const auto ts = parseUtc(j["ts"].get<std::string>());
        if (!ts) continue;
        LogLine line{*ts, j.value("type", ""), j.value("data", nlohmann::json::object())};
        if (line.type == "flight_finished") break;  // the file's end, never one of the flight's lines
        if (line.type == "flight_accepted") marked = true;
        const std::string id = line.data.is_object() ? line.data.value("flight_id", "") : "";
        if (blockedIn) {
            if (line.ts != *blockedIn) break;
            if (id.empty() || id == logFlightId) flight.push_back(std::move(line));
            continue;
        }
        if (!id.empty() && id != logFlightId) {
            if ((startAfterOtherFlights || marked) && !open &&
                (line.type == "block_in" || line.type == "flight_interrupted")) {
                flight.clear();
            }
            continue;
        }
        const bool end = open && line.type == "block_in" && id == logFlightId;
        if (line.type == "block_out" && id == logFlightId) open = true;
        const auto at = line.ts;
        flight.push_back(std::move(line));
        if (end && !withBlockInInstant) return flight;
        if (end) blockedIn = at;
    }
    return blockedIn ? flight : std::vector<LogLine>{};
}

std::vector<LogLine> loadFlightEvents(const std::filesystem::path& eventsDir, std::string_view logFlightId,
                                      bool startAfterOtherFlights, bool withBlockInInstant) {
    const auto file = flightLogFor(eventsDir, logFlightId);
    if (!file) return {};
    return loadFlightLines(file->path, logFlightId, startAfterOtherFlights, withBlockInInstant);
}

}  // namespace blocktime
