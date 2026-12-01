// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "live_flight.h"

#include <cmath>
#include <type_traits>
#include <utility>
#include <variant>

#include "event_log.h"

namespace blocktime {

namespace {

std::string keyOf(const std::optional<PlannedFlightView>& f) {
    if (!f) return {};
    return f->origin + "|" + f->destination + "|" + f->flightNumber + "|" + f->plannedAt + "|" +
           (f->plan ? f->plan->requestId : std::string()) + "|" + std::to_string(f->route.size());
}

std::optional<TimePoint> timeOf(const nlohmann::json& data) {
    if (!data.is_object()) return std::nullopt;
    const auto it = data.find("time");
    if (it == data.end() || !it->is_string()) return std::nullopt;
    return parseUtc(it->get<std::string>());
}

}  // namespace

bool LiveFlight::setFlight(std::optional<PlannedFlightView> view, bool settledBefore) {
    if (!view) return false;
    log_.setFlight(view->origin, view->plannedAt);  // the log starts over itself on a new origin or planning time
    std::string key = keyOf(view);
    if (key == key_) {
        flight_ = std::move(view);  // the same flight, maybe with a new estimate or acceptance
        return false;
    }
    key_ = std::move(key);
    ++generation_;
    flight_ = std::move(view);
    settledBefore_ = settledBefore;
    progress_ = RouteProgress(flight_->route);
    const int takeoffFuelLb = flight_->brief ? flight_->brief->rampLb - flight_->brief->taxiLb : 0;
    timeline_ = PlanTimeline(flight_->planFixes, progress_, takeoffFuelLb);
    const bool open = blockOut_ && !blockIn_;  // an open flight keeps its block out (the bridge's, as before)
    restart();
    if (!open) blockOut_.reset();
    if (settledBefore_) progress_.finish();  // its summary: the whole route was flown
    return true;
}

void LiveFlight::restart() {
    phase_.clear();
    airborne_ = touchedDown_ = false;
    liftoff_.reset();
    touchdown_.reset();
    blockIn_.reset();
    sampleAt_.reset();
    parking_.clear();
    progress_.reset();
}

void LiveFlight::onSample(const TelemetrySample& s, TimePoint at) {
    fuelLb_ = s.fuelTotalLb;
    if (!airborne_) return;
    progress_.update(s.latitudeDeg, s.longitudeDeg);
    sampleAt_ = at;
}

void LiveFlight::onBlockEvent(const BlockEvent& e) {
    std::visit(
        [this](const auto& ev) {
            using T = std::decay_t<decltype(ev)>;
            if constexpr (std::is_same_v<T, BlockOut>) {
                settledBefore_ = false;
                restart();
                blockOut_ = ev.time;
                log_.onEvent("block_out", nlohmann::json::object());
            } else if constexpr (std::is_same_v<T, BlockIn>) {
                progress_.finish();
                airborne_ = false;
                blockIn_ = ev.time;
                parking_ = ev.parking;
                log_.onEvent("block_in", nlohmann::json::object());
            } else if constexpr (std::is_same_v<T, FlightInterrupted>) {
                settledBefore_ = false;
                restart();
                blockOut_.reset();
                log_.onEvent("flight_interrupted", nlohmann::json::object());
            }
        },
        e);
}

void LiveFlight::onEvent(std::string_view type, const nlohmann::json& data) {
    log_.onEvent(type, data);
    if (type == "phase_changed") {
        if (data.is_object() && data.contains("phase") && data["phase"].is_string()) phase_ = data["phase"];
    } else if (type == "touchdown") {
        touchdown_ = timeOf(data);
        touchedDown_ = true;
    } else if (type == "liftoff") {
        airborne_ = true;
        // The recorder logs liftoff once per flight, so this only clears a touchdown in tests; a balked landing after
        // ground contact stays on the ground branch (rare, not handled).
        touchdown_.reset();
        touchedDown_ = false;
        liftoff_ = timeOf(data);
    }
}

Predictions LiveFlight::predictions(TimePoint now) const {
    if (!flight_ || settledBefore_) return {};
    FlightNow f{now};
    f.blockOut = blockOut_;
    f.liftoff = liftoff_;
    f.touchdown = touchdown_;
    if (f.liftoff && !f.touchdown && sampleAt_ && *sampleAt_ >= *f.liftoff) f.now = *sampleAt_;
    f.flownNm = progress_.flownNm();
    f.fuelLb = static_cast<int>(std::lround(fuelLb_));
    f.phase = phase_;
    return predict(timeline_, TaxiTimes{flight_->taxiOutS, flight_->taxiInS}, f);
}

}  // namespace blocktime
