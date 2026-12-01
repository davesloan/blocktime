// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "flight_session.h"

#include <cstring>
#include <format>
#include <utility>
#include <variant>

#include "event_log.h"
#include "feed_text.h"
#include "open_flight.h"
#include "telemetry_json.h"

namespace blocktime {

namespace {

PhaseSample toPhaseSample(const TelemetrySample& s, TimePoint time, double activeS) {
    PhaseSample p;
    p.time = time;
    p.activeS = activeS;
    p.parkingBrake = s.parkingBrake != 0;
    p.onGround = s.onGround != 0;
    p.altFt = s.indicatedAltitudeFt;
    p.aglFt = s.altitudeAglFt;
    p.vsFpm = s.verticalSpeedFpm;
    p.groundSpeedKt = s.groundSpeedKt;
    p.lat = s.latitudeDeg;
    p.lon = s.longitudeDeg;
    p.iasKt = s.indicatedAirspeedKt;
    p.flapsOut = s.flapsTrailingPct > kFlapsOutPct;
    return p;
}

std::string feedLine(std::string_view type, const nlohmann::json& data) {
    return utcTimestamp().substr(11, 8) + "  " + feedText(type, data);
}

}  // namespace

bool FlightSession::TelemetryLogger::onSample(const TelemetrySample& s, bool simRunning) {
    const SampleProblem p = checkSample(s, simRunning);
    if (p != SampleProblem::None) {
        ++skipped_;
        if (p != lastProblem_) {
            sink_.record("telemetry_invalid", {{"reason", toString(p)}});
            sink_.observer().onLine(std::format("{}  telemetry_invalid  {}", utcTimestamp().substr(11, 8), toString(p)),
                                    false);
        }
        lastProblem_ = p;
        hasLast_ = false;  // always log the first good sample after an invalid stretch
        return false;
    }
    // Skip a sample identical to the last one logged (snapshot + periodic often coincide; D-029).
    if (hasLast_ && std::memcmp(&s, &last_, sizeof(s)) == 0) return true;
    last_ = s;
    hasLast_ = true;
    nlohmann::json data = toJson(s);
    if (skipped_ > 0) {
        data["skipped_invalid"] = skipped_;
        skipped_ = 0;
    }
    lastProblem_ = SampleProblem::None;
    sink_.record("telemetry", data);
    sink_.observer().onTelemetry(s);
    return true;
}

void FlightSession::TelemetryLogger::writeLatest() {
    if (hasLast_) sink_.record("telemetry", toJson(last_));
}

void FlightSession::TelemetryLogger::reset() {
    lastProblem_ = SampleProblem::None;
    skipped_ = 0;
    hasLast_ = false;
}

FlightSession::FlightSession(EventSink& sink, const FlightTargetSlot& target)
    : sink_(sink),
      target_(target),
      telemetry_(sink),
      detector_([&target](const BlockSample& release) { return checkMatch(target.get(), release); }) {}

void FlightSession::recoverCrash(const std::filesystem::path& eventsDir) {
    // The caller holds the single-instance mutex, so this can't close a flight another recorder is still recording.
    if (auto id = findOpenFlight(eventsDir)) {
        sink_.observer().onLine(
            "Previous flight " + *id + " was left open (the recorder didn't close cleanly); logged as interrupted.",
            false);
        sink_.blockEvent(FlightInterrupted{*id, "recorder_crash"});  // the tracker has no flight yet
    }
}

void FlightSession::flightEvents(const std::vector<LogEvent>& events) {
    for (const LogEvent& e : events) sink_.flightEvent(e);
}

void FlightSession::flightOrPlain(const std::string& type, nlohmann::json data) {
    if (tracker_.flightOpen()) {
        data["flight_id"] = tracker_.flightId();
        sink_.history(type, data);
    } else {
        sink_.record(type, data);
    }
}

std::optional<BlockEvent> FlightSession::onSample(const TelemetrySample& s, bool simRunning, const SimContext& sim,
                                                  TimePoint now) {
    // Only samples that pass the junk filter may start or end a flight (D-025).
    if (!telemetry_.onSample(s, simRunning)) {
        detector_.onInvalidSample();
        return std::nullopt;
    }
    BlockSample b = toBlockSample(s, now);
    b.aircraftFolder = aircraftFolder(sim.aircraftPath);
    cockpit_.onPlain({s.lightLanding != 0, s.seatBeltSign != 0, s.gearExtended, sim.paused}, b.time);
    // The banner's answer: the same check a release would get, reported when it changes (D-088).
    if (!detector_.flightOpen()) {
        if (auto m = matches_.onSample(target_.get(), b)) sink_.observer().onMatch(*m);
    }
    auto e = detector_.onSample(b);
    if (e) blockEvent(*e, &s);
    if (tracker_.flightOpen()) flightEvents(tracker_.onSample(toPhaseSample(s, b.time, sim.activeSeconds)));
    return e;
}

// Every block event goes through here, so the tracker opens and closes with the flight.
void FlightSession::blockEvent(BlockEvent e, const TelemetrySample* s) {
    // The spot it happened at, from the loaded airports' parking (D-148).
    if (auto* out = std::get_if<BlockOut>(&e)) out->parking = tracker_.parkingAt(out->latDeg, out->lonDeg);
    if (auto* in = std::get_if<BlockIn>(&e)) in->parking = tracker_.parkingAt(in->latDeg, in->lonDeg);
    // A flight with a plan that wasn't accepted is accepted by block out, the marker first (D-250).
    if (std::holds_alternative<BlockOut>(e)) {
        if (const auto marker = acceptedAtBlockOut(target_.get())) {
            sink_.history(marker->type, marker->data);
            sink_.observer().onFlightEvent(marker->type, marker->data);
            sink_.observer().onLine(feedLine(marker->type, marker->data), false);
        }
    }
    sink_.blockEvent(e);
    if (const auto* out = std::get_if<BlockOut>(&e)) {
        flightEvents(tracker_.onBlockOut(*out, target_.get(), s ? s->indicatedAltitudeFt : 0));
        // The cockpit state at block out, with the flight's id (debrief, D-159).
        if (auto snap = cockpit_.snapshot(std::chrono::system_clock::now())) {
            (*snap)["flight_id"] = tracker_.flightId();
            sink_.history("cockpit", *snap);
            sink_.observer().onFlightEvent("cockpit", *snap);
        }
    } else if (const auto* in = std::get_if<BlockIn>(&e)) {
        flightEvents(tracker_.onBlockIn(*in, s ? s->indicatedAltitudeFt : 0));
    } else if (std::holds_alternative<FlightInterrupted>(e)) {
        tracker_.onFlightEnded();
    }
}

void FlightSession::onFastSample(const FastSample& f) { flightEvents(tracker_.onFastSample(f)); }

void FlightSession::onAltimeter(const AltimeterSample& a) { flightEvents(tracker_.onAltimeter(a)); }

void FlightSession::onAirport(AirportFacilities a) {
    // The runways are logged (D-126); the spot list is the scenery's static data and isn't (D-147).
    sink_.record("airport_runways", toJson(AirportRunways{a.icao, a.runways}));
    sink_.observer().onAirport(a);
    tracker_.setAirport(std::move(a));
}

void FlightSession::onThresholds(const AirportRunways& r) {
    // D-262: logged on their own line, then merged into the runways the tracker holds (or will).
    const nlohmann::json data = thresholdsJson(r);
    sink_.record("airport_thresholds", data);
    tracker_.setThresholds(data);
}

void FlightSession::onGsx(const GsxValues& v, TimePoint now) { flightEvents(gsx_.onValues(v, now)); }

void FlightSession::onCockpit(const PmdgCockpit& c, TimePoint now) {
    cockpit_.onPmdg(c, now);
    if (c.mcp) autopilotPanel_.onPanel(*c.mcp, now);
}

void FlightSession::onSiSeatbelt(double value) {
    // D-296's probe: SayIntentions' seat-belt L:var as the sim sees it, on change.
    nlohmann::json data = {{"value", value}, {"time", utcTimestamp()}};
    flightOrPlain("si_seatbelt_lvar", data);
    if (tracker_.flightOpen()) data["flight_id"] = tracker_.flightId();
    sink_.observer().onLine(feedLine("si_seatbelt_lvar", data), false);
}

void FlightSession::onSimState(bool running) {
    // Leaving the flight (main menu, restart, quit) ends it; it is never resumed (D-046, D-047).
    if (!running) {
        if (auto e = detector_.onSimStopped()) blockEvent(*e, nullptr);
    }
    // The app's GsxTimeline drops the next leg's services when the sim session ends (D-138). SimConnection logged it
    // already; the app is only told.
    gsx_.reset();
    sink_.observer().onFlightEvent(running ? "sim_running" : "sim_stopped", {{"time", utcTimestamp()}});
}

void FlightSession::onSessionEnded(std::string_view reason) {
    if (auto e = detector_.onSessionEnded(reason)) blockEvent(*e, nullptr);
    gsx_.reset();
    sink_.observer().onFlightEvent("sim_stopped", {{"time", utcTimestamp()}});
}

void FlightSession::onSimOpened() {
    telemetry_.reset();
    cockpit_.reset();
    autopilotPanel_.reset();
}

void FlightSession::onConnected() { matches_.reset(); }

void FlightSession::recheckMatch() {
    if (detector_.flightOpen()) return;
    if (auto m = matches_.recheck(target_.get())) sink_.observer().onMatch(*m);
}

void FlightSession::onAppEvent(const LogEvent& e, bool atExit) {
    // The ATIS, ATC and gate are the flight's history too (the debrief's review reads them), so they're held on a
    // failed write like the rest.
    sink_.history(e.type, e.data);
    if (atExit) return;
    if (e.type == "arrival_gate" || e.type == "flight_accepted" || e.type == "flight_finished" ||
        (e.type == "si_seatbelt" && e.data.value("step", "") == "response")) {
        sink_.observer().onLine(feedLine(e.type, e.data), false);
    }
    sink_.observer().onFlightEvent(e.type, e.data);
    // Accept is the flight's start (D-236): the cockpit and the airplane as they are now, after the marker.
    if (e.type == "flight_accepted") {
        if (auto snap = cockpit_.snapshot(std::chrono::system_clock::now())) sink_.history("cockpit", *snap);
        telemetry_.writeLatest();
    }
}

void FlightSession::tick(TimePoint now) {
    // With the flight's id while one is open. The cockpit tells the in-flight panel's lamps (D-195).
    if (auto data = cockpit_.due(now)) {
        flightOrPlain("cockpit", *data);
        if (tracker_.flightOpen()) (*data)["flight_id"] = tracker_.flightId();
        sink_.observer().onFlightEvent("cockpit", *data);
    }
    if (auto data = autopilotPanel_.due(now)) flightOrPlain("autopilot_panel", *data);
}

}  // namespace blocktime
