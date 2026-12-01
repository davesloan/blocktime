// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "seatbelt_announcer.h"

#include "sayintentions.h"

namespace blocktime {

namespace {

const char* selectorName(int s) { return s == 0 ? "off" : s == 1 ? "auto" : "on"; }

}  // namespace

void SeatbeltAnnouncer::onBlockOut() {
    open_ = true;
    primePending_ = true;
    airborne_ = false;
    lastSent_.reset();
    handled_ = selector_;
    phase_.clear();
}

void SeatbeltAnnouncer::onFlightEnd() {
    open_ = false;
    primePending_ = false;
    airborne_ = false;
}

void SeatbeltAnnouncer::onAirborne(bool airborne) { airborne_ = airborne; }

void SeatbeltAnnouncer::onPhase(const std::string& phase) { phase_ = phase; }

void SeatbeltAnnouncer::onSelector(int selector, bool gearDown, TimePoint now) {
    gearDown_ = gearDown;
    if (selector_ != selector) changedAt_ = now;
    selector_ = selector;
}

nlohmann::json SeatbeltAnnouncer::state(TimePoint now) const {
    nlohmann::json s = {
        {"selector", selector_ ? selectorName(*selector_) : "unknown"},
        {"selector_raw", selector_ ? nlohmann::json(*selector_) : nlohmann::json()},
        {"airborne", airborne_},
        {"gear_down", gearDown_},
        {"phase", phase_},
        {"last_sent", lastSent_ ? nlohmann::json(*lastSent_) : nlohmann::json()},
        {"settled_s", std::chrono::duration_cast<std::chrono::seconds>(now - changedAt_).count()},
    };
    return s;
}

std::optional<SeatbeltDecision> SeatbeltAnnouncer::due(TimePoint now) {
    if (!open_ || !selector_) return std::nullopt;
    SeatbeltDecision d;
    if (primePending_) {
        // AUTO on the ground shows the sign (gear down), so it primes as on.
        primePending_ = false;
        handled_ = selector_;
        d.send = true;
        d.value = *selector_ == 0 ? 0 : 1;
        d.trigger = "block_out";
        d.state = state(now);
        lastSent_ = d.value;
        return d;
    }
    if (handled_ == selector_ || now - changedAt_ < settle_) return std::nullopt;
    handled_ = selector_;
    d.trigger = "switch";
    if (!airborne_) {
        d.reason = "on_ground";
    } else if (*selector_ == 1) {
        // What AUTO shows depends on the airplane's own logic, so SI's light is left alone, and is no longer known.
        d.reason = "auto";
        lastSent_.reset();
    } else {
        d.value = *selector_ == 2 ? 1 : 0;
        if (lastSent_ == d.value) {
            d.reason = "unchanged";
        } else {
            d.send = true;
        }
    }
    d.state = state(now);
    if (d.send) lastSent_ = d.value;
    return d;
}

nlohmann::json seatbeltSkipLine(const SeatbeltDecision& d) {
    return {{"step", "skipped"}, {"trigger", d.trigger}, {"reason", d.reason}, {"state", d.state}};
}

nlohmann::json seatbeltRequestLine(const SeatbeltDecision& d) {
    const std::string value = std::to_string(d.value);
    return {{"step", "request"},
            {"trigger", d.trigger},
            {"value", d.value},
            {"url", setVarUrlForLog(kSiSeatbeltVar, value, kSiSeatbeltCategory)},
            {"params", {{"var", kSiSeatbeltVar}, {"value", value}, {"category", kSiSeatbeltCategory}}},
            {"state", d.state}};
}

nlohmann::json seatbeltResponseLine(const SeatbeltDecision& d, const SiCallResult& r) {
    nlohmann::json e = {{"step", "response"},       {"trigger", d.trigger},     {"value", d.value},
                        {"http_status", r.httpStatus}, {"elapsed_ms", r.elapsedMs}};
    if (r.body.size() > kSeatbeltBodyLimit) {
        e["body"] = r.body.substr(0, kSeatbeltBodyLimit);
        e["body_truncated"] = true;
    } else {
        e["body"] = r.body;
    }
    std::string error = atisError(r.body);  // SayIntentions' own words first
    if (error.empty()) error = r.error;
    if (error.empty() && (r.httpStatus < 200 || r.httpStatus >= 300)) error = "HTTP " + std::to_string(r.httpStatus);
    e["result"] = error.empty() ? "ok" : "error";
    if (!error.empty()) e["error"] = error;
    return e;
}

}  // namespace blocktime
