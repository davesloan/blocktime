// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "event_sink.h"

#include <utility>

#include "event_log.h"
#include "feed_text.h"

namespace blocktime {

using namespace std::chrono_literals;

EventSink::EventSink(WriteFn write, RecorderObserver& observer, SteadyTime start)
    : write_(std::move(write)),
      observer_(observer),
      outbox_([this](std::string_view type, const nlohmann::json& data) { return write_(type, data); }),
      lastTry_(start) {}

void EventSink::history(const std::string& type, const nlohmann::json& data) { outbox_.send(type, data); }

bool EventSink::record(std::string_view type, const nlohmann::json& data) { return write_(type, data); }

void EventSink::flightEvent(const LogEvent& e) {
    history(e.type, e.data);
    observer_.onFlightEvent(e.type, e.data);
    if (const std::string line = flightLine(e); !line.empty()) observer_.onLine(line, false);
}

void EventSink::blockEvent(const BlockEvent& e) {
    const nlohmann::json data = toJson(e);
    if (!outbox_.send(std::string(eventType(e)), data)) {
        observer_.onLine("WARNING: " + std::string(eventType(e)) +
                             " could not be written to the log; retrying every 5 s. " +
                             data.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace),
                         false);
    }
    observer_.onLine(utcTimestamp().substr(11, 8) + "  " + blockFeedText(e), false);
    observer_.onBlockEvent(e);
}

void EventSink::retry(SteadyTime now) {
    if (outbox_.pending() > 0 && now - lastTry_ >= 5s) {
        lastTry_ = now;
        if (outbox_.flush()) observer_.onLine("Held events written to the log.", false);
    }
    reportHeld();
}

void EventSink::reportHeld() {
    const bool held = outbox_.pending() > 0;
    if (held == heldShown_) return;
    heldShown_ = held;
    observer_.onProblem(held ? "Some events couldn't be written to the log. BlockTime holds them and tries again "
                               "every 5 s: keep it open until this message goes."
                             : "");
}

void EventSink::finish() {
    if (outbox_.flush()) return;
    for (const auto& [type, data] : outbox_.held()) {
        observer_.onLine("LOST: " + type + " " + data.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace),
                         true);
    }
}

std::string flightLine(const LogEvent& e) {
    const std::string text = feedText(e.type, e.data);
    return text.empty() ? text : utcTimestamp().substr(11, 8) + "  " + text;
}

}  // namespace blocktime
