// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where the recorder's events go (review 3.5, D-301): the log first, then the app (D-008). The durability rules are
// here, in one tested place:
//   - a flight's history (block events, the tracker's and GSX's events, the app's events, the cockpit with a flight
//     open) goes through the outbox: a failed write is held and retried every 5 s, in order (D-049, D-227);
//   - the rest (telemetry, airport data, the cockpit between flights) is written once and dropped on a failed write;
//   - the app is told after the write was tried, held or not;
//   - at exit whatever is still held is printed as LOST: lines so it can be recovered by hand.

#pragma once

#include <chrono>
#include <functional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "block_detector.h"
#include "event_outbox.h"
#include "log_event.h"
#include "recorder_observer.h"

namespace blocktime {

class EventSink {
public:
    using WriteFn = std::function<bool(std::string_view type, const nlohmann::json& data)>;
    using SteadyTime = std::chrono::steady_clock::time_point;

    // `start` begins the 5 s wait before the first retry.
    EventSink(WriteFn write, RecorderObserver& observer, SteadyTime start = std::chrono::steady_clock::now());
    EventSink(const EventSink&) = delete;  // the outbox writes through this object
    EventSink& operator=(const EventSink&) = delete;

    // Part of a flight's history: through the outbox. The app isn't told here.
    void history(const std::string& type, const nlohmann::json& data);
    // Not history: written once; returns false if the write failed (the event is dropped).
    bool record(std::string_view type, const nlohmann::json& data);
    // A tracker or GSX event: history, then the app's onFlightEvent, then its feed line if it has one.
    void flightEvent(const LogEvent& e);
    // A block event: through the outbox, a WARNING line with its data if it was held, its feed line, then the app.
    void blockEvent(const BlockEvent& e);
    // Retries held events at most every 5 s, and tells the app once when events start or stop being held.
    void retry(SteadyTime now);
    // The last flush at exit; anything still held becomes a LOST: line (error set).
    void finish();

    std::size_t pending() const { return outbox_.pending(); }
    RecorderObserver& observer() { return observer_; }

private:
    void reportHeld();

    WriteFn write_;
    RecorderObserver& observer_;
    EventOutbox outbox_;
    SteadyTime lastTry_;
    bool heldShown_ = false;
};

// A short feed line for a flight event worth seeing as it happens ("12:04:31  Liftoff, runway 27"); "" for the rest.
std::string flightLine(const LogEvent& e);

}  // namespace blocktime
