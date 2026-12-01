// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A log that records what's written (and can fail on demand) and an observer that records what it's told, in one
// shared timeline, for testing the recorder's ordering rules without the sim (review 3.5, D-301).

#pragma once

#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "recorder_observer.h"

namespace blocktime::test {

struct Recorded {
    std::string what;  // "write <type>", "tell <type>", "line", "problem", "match", "telemetry", "airport"
    nlohmann::json data;
    std::string text;  // the line or problem text
};

class RecordingLog {
public:
    explicit RecordingLog(std::vector<Recorded>& timeline) : timeline_(timeline) {}
    bool fail = false;
    bool write(std::string_view type, const nlohmann::json& data) {
        if (fail) return false;
        timeline_.push_back({"write " + std::string(type), data, {}});
        return true;
    }
    auto fn() {
        return [this](std::string_view type, const nlohmann::json& data) { return write(type, data); };
    }

private:
    std::vector<Recorded>& timeline_;
};

class RecordingObserver : public RecorderObserver {
public:
    explicit RecordingObserver(std::vector<Recorded>& timeline) : timeline_(timeline) {}
    void onStarted(const std::filesystem::path&) override {}
    void onLine(const std::string& line, bool error) override {
        timeline_.push_back({error ? "lost" : "line", {}, line});
    }
    void onConnection(ConnectionState) override {}
    void onTelemetry(const TelemetrySample&) override { timeline_.push_back({"telemetry", {}, {}}); }
    void onBlockEvent(const BlockEvent& e) override {
        timeline_.push_back({"tell " + std::string(eventType(e)), toJson(e), {}});
    }
    void onMatch(const MatchResult&) override { timeline_.push_back({"match", {}, {}}); }
    void onFlightEvent(const std::string& type, const nlohmann::json& data) override {
        timeline_.push_back({"tell " + type, data, {}});
    }
    void onAirport(const AirportFacilities&) override { timeline_.push_back({"airport", {}, {}}); }
    void onProblem(const std::string& problem) override { timeline_.push_back({"problem", {}, problem}); }

private:
    std::vector<Recorded>& timeline_;
};

// The timeline's entries that start with one of the prefixes ("write ", "tell "), in order: "write block_out", ...
inline std::vector<std::string> steps(const std::vector<Recorded>& timeline,
                                      std::initializer_list<std::string_view> prefixes = {"write ", "tell "}) {
    std::vector<std::string> out;
    for (const Recorded& r : timeline) {
        for (std::string_view p : prefixes) {
            if (r.what.starts_with(p)) {
                out.push_back(r.what);
                break;
            }
        }
    }
    return out;
}

}  // namespace blocktime::test
