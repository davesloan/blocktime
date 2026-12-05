// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the recorder tells the app (D-053). Plain C++ in blocktime-core, so FlightSession and EventSink can be tested
// with a recording observer (review 3.5, D-301). The app's implementation is BridgeObserver.

#pragma once

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

#include "block_detector.h"
#include "flight_match.h"
#include "parking.h"
#include "sim_vars.h"

namespace blocktime {

enum class ConnectionState { WaitingForSim, SimStarting, Connected };

// Called on the thread that runs Recorder::run(). An implementation that hands things to another thread must copy
// what it is given.
class RecorderObserver {
public:
    virtual ~RecorderObserver() = default;
    // recorder_started was written; logging goes to logDir.
    virtual void onStarted(const std::filesystem::path& logDir) = 0;
    // A status or warning line. error = it is a LOST: line (an event that could never be written, D-049).
    virtual void onLine(const std::string& line, bool error) = 0;
    virtual void onConnection(ConnectionState state) = 0;
    // A valid telemetry sample, after it was logged.
    virtual void onTelemetry(const TelemetrySample& s) = 0;
    // A block event, after the outbox has taken it (written, or held for retry).
    virtual void onBlockEvent(const BlockEvent& e) = 0;
    // The matching check's answer for the current sample changed, while no flight is open (D-088). Also sent once
    // after each connect. The app shows "Not recording" from it.
    virtual void onMatch(const MatchResult& /*match*/) {}
    // A flight event after it was logged: phase_changed, level_off, flight_marker, liftoff, touchdown, ... (milestone
    // 7, FlightTracker). The app builds the six stages from these.
    virtual void onFlightEvent(const std::string& /*type*/, const nlohmann::json& /*data*/) {}
    // An airport's runways and parking spots from the sim, each time they're read (the planned flight's origin and
    // destination). The app picks the arrival gate from them (D-147).
    virtual void onAirport(const AirportFacilities& /*airport*/) {}
    // Size Test branch: the parking spots of an airport asked for from the Size Test screen.
    virtual void onSizeTest(const AirportFacilities& /*airport*/) {}
    // Something stops events reaching the log: the log folder can't be written, or events are held for a retry
    // (D-049). "" once it's cleared. The app shows it on Live, whatever the feed shows (review 1.8).
    virtual void onProblem(const std::string& /*problem*/) {}
};

}  // namespace blocktime
