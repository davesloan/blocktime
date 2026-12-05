// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The recorder loop (D-053), run on its own thread by the app. Every status line goes to the observer, which shows it
// in the app's event feed.

#include "recorder.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <format>
#include <thread>
#include <type_traits>
#include <variant>

#include "event_log.h"
#include "event_sink.h"
#include "flight_session.h"
#include "sim_connection.h"

namespace blocktime {

using namespace std::chrono_literals;

namespace {

// Reconnect back-off (D-024): 10 s, 20 s after 30 min of waiting, 40 s after 60 min.
std::chrono::seconds retryInterval(std::chrono::steady_clock::duration waited) {
    if (waited >= 60min) return 40s;
    if (waited >= 30min) return 20s;
    return 10s;
}

// Sleeps in small steps so a stop request stays responsive.
void sleepFor(std::chrono::milliseconds total, const std::atomic<bool>& stop) {
    const auto until = std::chrono::steady_clock::now() + total;
    while (!stop && std::chrono::steady_clock::now() < until) std::this_thread::sleep_for(100ms);
}

int engineCount(const TelemetrySample& s) { return std::clamp(s.numEngines, 0, 4); }

}  // namespace

int enginesRunning(const TelemetrySample& s) {
    int n = 0;
    for (int i = 0; i < engineCount(s); ++i) n += s.engCombustion[i] != 0 ? 1 : 0;
    return n;
}

Recorder::Recorder(std::filesystem::path logDir, RecorderObserver& observer, const FlightTargetSlot& target,
                   AppEventQueue& appEvents, RecorderOptions options)
    : logDir_(std::move(logDir)), observer_(observer), target_(target), appEvents_(appEvents), options_(options) {}

int Recorder::run(const std::atomic<bool>& stop) {
    RecorderObserver& observer = observer_;
    EventLog log(logDir_);
    // A log folder that can't be written (locked, full, gone) is tried again every 5 s rather than given up on: a
    // recorder that ended here would leave a whole leg unrecorded with nothing on screen (review 1.8).
    for (bool told = false; !log.write("recorder_started", {{"version", BLOCKTIME_VERSION}});) {
        if (!told) {
            observer.onProblem("Can't write to the log folder (" + log.dir().string() +
                               "), so nothing is being recorded. BlockTime tries again every 5 s.");
            told = true;
        }
        sleepFor(5s, stop);
        if (stop) return 1;
    }
    observer.onProblem("");
    // The log first, then the app; a flight's history is held and retried on a failed write (EventSink, D-227).
    EventSink sink([&log](std::string_view type, const nlohmann::json& data) { return log.write(type, data); },
                   observer);
    observer.onStarted(log.dir());

    // The detectors, the tracker and the monitors (FlightSession); this loop only connects, pumps and hands it records.
    const FlightTargetSlot& target = target_;
    FlightSession session(sink, target);
    // A recorder that was killed (or a power cut) left its open flight without an end; close it now (D-048).
    session.recoverCrash(log.dir());

    // The airports last asked for, so a new planned flight asks again (D-126, D-147).
    std::vector<std::string> airportsAsked;
    const auto askAirports = [&](SimConnection& sim) {
        const auto t = target.get();
        if (!t) return;
        std::vector<std::string> want{t->originIcao, t->destinationIcao};
        if (want != airportsAsked && sim.requestAirports(want)) airportsAsked = std::move(want);
    };
    // The callbacks run inside sim.pump(), after sim is built, so they may use it.
    SimConnection sim(log, [&](const TelemetrySample& s, bool running) {
        const auto e = session.onSample(s, running, SimContext{sim.aircraftPath(), sim.paused(), sim.activeSeconds()},
                                        std::chrono::system_clock::now());
        // The probe looks at the airports again after a flight, when the arrival's parking matters (D-116).
        if (options_.probe && e && std::holds_alternative<BlockIn>(*e)) {
            if (const auto t = target.get()) sim.requestProbeFacilities({t->originIcao, t->destinationIcao});
        }
        sim.setFastSampling(session.wantsFastSampling());
    }, [&](bool running) {
        session.onSimState(running);
        sim.setFastSampling(session.wantsFastSampling());
    }, options_.probe);
    sim.setFlightCallbacks(
        [&](const FastSample& f) {
            session.onFastSample(f);
            sim.setFastSampling(session.wantsFastSampling());
        },
        [&](const AltimeterSample& a) { session.onAltimeter(a); },
        [&](AirportFacilities a) { session.onAirport(std::move(a)); },
        [&](const GsxValues& v) { session.onGsx(v, std::chrono::system_clock::now()); });
    sim.setCockpitCallback([&](const PmdgCockpit& p) { session.onCockpit(p, std::chrono::system_clock::now()); });
    sim.setSiSeatbeltCallback([&](double value) { session.onSiSeatbelt(value); });
    sim.setThresholdsCallback([&](AirportRunways a) { session.onThresholds(a); });
    sim.setSizeTestCallback([&](AirportFacilities a) { observer.onSizeTest(a); });
    if (options_.probe) observer.onLine("Probe on: logging GSX, PMDG and airport data (D-116).", false);
    auto waitingSince = std::chrono::steady_clock::now();
    bool announcedWaiting = false;
    bool announcedConnected = false;

    while (!stop) {
        sink.retry(std::chrono::steady_clock::now());
        // The app's events (D-127): logged first, then told back, so Live sees e.g. the arrival gate (D-147).
        for (const LogEvent& e : appEvents_.drain()) session.onAppEvent(e, false);
        if (!sim.isOpen()) {
            if (sim.open()) {
                observer.onLine("Sim found, waiting for it to finish starting...", false);
                observer.onConnection(ConnectionState::SimStarting);
                announcedWaiting = false;
                announcedConnected = false;
                session.onSimOpened();
            } else {
                if (!announcedWaiting) {
                    observer.onLine("Waiting for sim...", false);
                    observer.onConnection(ConnectionState::WaitingForSim);
                    announcedWaiting = true;
                }
                sleepFor(retryInterval(std::chrono::steady_clock::now() - waitingSince), stop);
                continue;
            }
        }

        const bool alive = sim.pump();
        session.tick(std::chrono::system_clock::now());
        if (sim.handshakeComplete() && !announcedConnected) {
            session.onConnected();  // the matching check reports afresh in this session
            airportsAsked.clear();
            observer.onLine("Connected to sim.", false);
            if (options_.probe) {
                if (const auto t = target.get()) sim.requestProbeFacilities({t->originIcao, t->destinationIcao});
            }
            observer.onConnection(ConnectionState::Connected);
            announcedConnected = true;
        }
        if (announcedConnected) askAirports(sim);
        if (announcedConnected && options_.sizeTest) {
            if (const auto icao = options_.sizeTest->take()) sim.requestSizeTest(*icao);
        }
        // A plan made or cancelled while the airplane sits still: no sample comes, so check the last one again.
        if (announcedConnected) session.recheckMatch();
        if (!alive) {
            observer.onLine(std::string(announcedConnected ? "Disconnected (" : "Gave up waiting for sim (") +
                                sim.lostReason() + ").",
                            false);
            const std::string reason = sim.lostReason();
            sim.close(reason);
            session.onSessionEnded(reason);
            waitingSince = std::chrono::steady_clock::now();
            continue;
        }
        std::this_thread::sleep_for(100ms);
    }

    sim.close("recorder_exit");
    session.onSessionEnded("recorder_exit");
    for (const LogEvent& e : appEvents_.drain()) session.onAppEvent(e, true);
    sink.finish();  // last chance for held events; anything still held is printed as LOST: (D-049)
    log.write("recorder_stopped");
    observer.onLine("Stopped.", false);
    return 0;
}

}  // namespace blocktime
