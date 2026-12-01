// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The recorder's wiring (review 3.5, D-301): the junk filter, the block detector, the matching check, the flight
// tracker and the cockpit, autopilot and GSX monitors, fed one decoded record at a time, writing through an EventSink.
// Recorder::run keeps the log, the sim connection and the loop; each SimConnection callback is one call here. Plain
// C++, so the ordering rules are tested and a recorded flight can be fed back through it.
//
// The ordering rules:
//   - an event is logged, then the app is told (EventSink);
//   - at block out: a flight_accepted marker first when the target wasn't accepted (D-250), then block_out, then the
//     tracker's events (pushback, the altimeter), then the cockpit snapshot with the flight's id (D-159);
//   - at block in: block_in, then the tracker's phase_changed arrived (settlement adds arrived itself, since it reads
//     the log on block_in);
//   - a new sim session restarts the cockpit and autopilot monitors and the junk filter; a session that ends ends the
//     open flight (D-046, D-047) and tells the app sim_stopped;
//   - at exit the app's last events are only logged.

#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "app_event_queue.h"
#include "autopilot_panel.h"
#include "block_detector.h"
#include "cockpit_monitor.h"
#include "event_sink.h"
#include "flight_match.h"
#include "flight_tracker.h"
#include "gsx_watcher.h"
#include "match_reporter.h"
#include "parking.h"
#include "sim_vars.h"
#include "telemetry_filter.h"

namespace blocktime {

// What the sample callback adds from the connection: the loaded aircraft, the pause and the unpaused seconds.
struct SimContext {
    std::string aircraftPath;  // aircraft.cfg's path; its folder is what the matching check compares (D-112)
    bool paused = false;
    double activeSeconds = 0;
};

class FlightSession {
public:
    FlightSession(EventSink& sink, const FlightTargetSlot& target);

    // A flight a killed recorder (or a power cut) left open in eventsDir is closed as recorder_crash (D-048).
    void recoverCrash(const std::filesystem::path& eventsDir);

    // A sample: logged (or why it was rejected), checked against the plan, through the block detector and the tracker.
    // Returns the block event it caused, after it was handled (the recorder uses it for --probe).
    std::optional<BlockEvent> onSample(const TelemetrySample& s, bool simRunning, const SimContext& sim, TimePoint now);
    void onFastSample(const FastSample& f);
    void onAltimeter(const AltimeterSample& a);
    void onAirport(AirportFacilities a);
    void onThresholds(const AirportRunways& r);
    void onGsx(const GsxValues& v, TimePoint now);
    void onCockpit(const PmdgCockpit& c, TimePoint now);
    void onSiSeatbelt(double value);
    void onSimState(bool running);
    void onSessionEnded(std::string_view reason);
    // The sim was found (a new session): the junk filter and the monitors start afresh.
    void onSimOpened();
    // The connection's handshake finished: the matching check reports afresh.
    void onConnected();
    // A plan made or cancelled while the airplane sits still: the last sample's check again.
    void recheckMatch();
    // One of the app's events (D-127): logged, then told back. At exit they are only logged.
    void onAppEvent(const LogEvent& e, bool atExit);
    // Every loop: the cockpit and the autopilot panel, when due.
    void tick(TimePoint now);

    bool wantsFastSampling() const { return tracker_.wantsFastSampling(); }

private:
    void blockEvent(BlockEvent e, const TelemetrySample* s);
    void flightEvents(const std::vector<LogEvent>& events);
    // History while a flight is open (with its id), a plain write otherwise.
    void flightOrPlain(const std::string& type, nlohmann::json data);

    // Turns raw samples into telemetry / telemetry_invalid events, logging invalid only on change.
    class TelemetryLogger {
    public:
        explicit TelemetryLogger(EventSink& sink) : sink_(sink) {}
        // Logs the sample (or why it was rejected). Returns whether it is valid, i.e. safe for block detection.
        bool onSample(const TelemetrySample& s, bool simRunning);
        // The last good sample again, for the flight_accepted snapshot (D-236). Nothing before the first one.
        void writeLatest();
        void reset();

    private:
        EventSink& sink_;
        SampleProblem lastProblem_ = SampleProblem::None;
        long long skipped_ = 0;
        TelemetrySample last_{};
        bool hasLast_ = false;
    };

    EventSink& sink_;
    const FlightTargetSlot& target_;
    TelemetryLogger telemetry_;
    BlockDetector detector_;
    MatchReporter matches_;  // the banner's answer (D-088); reset at each connect
    FlightTracker tracker_;  // one flight's phases, runways, touchdown and altimeter (milestone 7)
    CockpitMonitor cockpit_;  // the cockpit state the debrief checks (D-159), on change while connected
    AutopilotPanelMonitor autopilotPanel_;  // the MCP's windows and modes (D-276), once settled for 3 s
    GsxWatcher gsx_;  // GSX's services, whether or not a flight is open (D-073, D-138)
};

}  // namespace blocktime
