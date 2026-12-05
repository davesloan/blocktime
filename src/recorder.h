// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The recorder's main loop: connect to MSFS, log telemetry, detect block out / block in, end every flight (D-031,
// D-032, D-046..D-049). It knows nothing about consoles or windows: everything a user should see goes to a
// RecorderObserver, so the loop has no UI code in it (D-053).

#pragma once

#include <atomic>
#include <mutex>
#include <optional>
#include <filesystem>
#include <string>

#include "app_event_queue.h"
#include "block_detector.h"
#include "flight_match.h"
#include "parking.h"
#include "recorder_observer.h"
#include "sim_vars.h"

namespace blocktime {

// Size Test branch: an airport the app wants the parking spots of, picked up by the recorder loop.
class SizeTestSlot {
public:
    void set(std::string icao) {
        std::lock_guard lock(mutex_);
        icao_ = std::move(icao);
    }
    std::optional<std::string> take() {
        std::lock_guard lock(mutex_);
        auto out = std::move(icao_);
        icao_.reset();
        return out;
    }

private:
    std::mutex mutex_;
    std::optional<std::string> icao_;
};

struct RecorderOptions {
    bool probe = false;  // --probe: log what milestones 7-10 need to learn (D-116, sim_probe.h)
    SizeTestSlot* sizeTest = nullptr;
};

class Recorder {
public:
    // `target` is the planned flight, set by the app; every brake release is checked against it (D-088).
    // `appEvents` holds what the app wants in the log (the ATIS and ATC exchanges); the loop writes them (D-127).
    Recorder(std::filesystem::path logDir, RecorderObserver& observer, const FlightTargetSlot& target,
             AppEventQueue& appEvents, RecorderOptions options = {});

    // Runs until `stop` is true, then closes cleanly: ends the sim session (an open flight is interrupted with
    // reason recorder_exit), flushes held block events and writes recorder_stopped. Returns 0, or 1 if
    // recorder_started couldn't be written.
    int run(const std::atomic<bool>& stop);

    const std::filesystem::path& logDir() const { return logDir_; }

private:
    std::filesystem::path logDir_;
    RecorderObserver& observer_;
    const FlightTargetSlot& target_;
    AppEventQueue& appEvents_;
    RecorderOptions options_;
};

// Engines with combustion, out of clamp(NUMBER OF ENGINES, 0, 4).
int enginesRunning(const TelemetrySample& s);

}  // namespace blocktime
