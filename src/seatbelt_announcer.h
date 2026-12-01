// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The seat-belt announcement through SayIntentions (D-277, D-296): when to set SI's L:SIAI_SEATBELT_LIGHT with SAPI's
// setVar, and the si_seatbelt lines that log every decision, request and answer. Pure logic; FlightWatcher sends the
// calls.
//
// Assumptions, none confirmed in the sim yet (docs/notes/sayintentions-api.md):
// - setting the variable in flight makes SI's cabin crew read the matching announcement, and setting it to the value it
//   already holds makes none (so BlockTime can't double an announcement SI made from the switch on its own);
// - SI takes the first value it sees as the starting state, without an announcement: hence the prime at block out.

#pragma once

#include <chrono>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

namespace blocktime {

using TimePoint = std::chrono::system_clock::time_point;

inline constexpr const char* kSiSeatbeltVar = "SIAI_SEATBELT_LIGHT";
inline constexpr const char* kSiSeatbeltCategory = "L";
// A switch move counts once the selector has rested this long, so ON → OFF passing AUTO is one move.
inline constexpr auto kSeatbeltSettle = std::chrono::seconds(3);
// A response body longer than this is cut in the log.
inline constexpr std::size_t kSeatbeltBodyLimit = 2000;

struct SeatbeltDecision {
    bool send = false;
    int value = 0;        // 0 off, 1 on (when send)
    std::string trigger;  // "block_out" (the prime) or "switch"
    std::string reason;   // why not, when !send: "auto", "on_ground", "unchanged"
    nlohmann::json state; // the trigger state: selector, selector_raw, airborne, gear_down, phase, last_sent, settled_s
};

class SeatbeltAnnouncer {
public:
    explicit SeatbeltAnnouncer(std::chrono::milliseconds settle = kSeatbeltSettle) : settle_(settle) {}
    void onBlockOut();                // a flight opens: prime SI with the current sign
    void onFlightEnd();               // block in or an interruption: nothing more until the next block out
    void onAirborne(bool airborne);   // liftoff (or a phase in the air) / touchdown (or landing)
    void onPhase(const std::string& phase);
    // The cockpit line's seat_belts (0 off, 1 auto, 2 on) and gear_down.
    void onSelector(int selector, bool gearDown, TimePoint now);
    // What to do now, at most once per prime or settled move; nullopt when there's nothing new.
    std::optional<SeatbeltDecision> due(TimePoint now);

private:
    nlohmann::json state(TimePoint now) const;

    std::chrono::milliseconds settle_;
    bool open_ = false, primePending_ = false, airborne_ = false, gearDown_ = false;
    std::optional<int> selector_, handled_, lastSent_;
    TimePoint changedAt_{};
    std::string phase_;
};

// The answer to one SAPI call, as QtPlanner saw it. The body has any key masked already.
struct SiCallResult {
    int httpStatus = 0;     // 0 when no answer came
    std::string body;
    std::string error;      // a network failure or missing keys; "" otherwise
    long long elapsedMs = 0;
};

// The si_seatbelt lines' data (FlightWatcher adds flight_id and time).
nlohmann::json seatbeltSkipLine(const SeatbeltDecision& d);
nlohmann::json seatbeltRequestLine(const SeatbeltDecision& d);
// result "ok" for HTTP 2xx without SI's {"error": ...}, else "error" with the reason.
nlohmann::json seatbeltResponseLine(const SeatbeltDecision& d, const SiCallResult& r);

}  // namespace blocktime
