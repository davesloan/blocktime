// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SayIntentions' getWX (docs/notes/sayintentions-api.md): the active runways for New Flight's planning (D-105). The
// app sends the request, with the developer key in a header; this builds the URL and reads the answer loosely,
// since the live fields differ from the documented ones.

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "departure_conditions.h"

namespace blocktime {

// The developer key isn't part of the URL: it goes in the X-Developer-Key header.
std::string getWxUrl(std::string_view apiKey, std::string_view origin, std::string_view destination);

struct AtisRunways {
    std::string origin, destination;  // "" = none found; SimBrief chooses
};

// The origin's departing runway and the destination's arriving one (D-270): the candidates are the runways the
// spoken ATIS names for that use, else SI's active_runways_* list (it can run one ATIS ahead of the spoken text),
// else active_runway; pickRunway chooses among them with the METAR's wind. Anything unreadable gives "".
AtisRunways parseAtisRunways(std::string_view json, std::string_view origin, std::string_view destination);

// The candidate most into the wind: the most headwind, speed × cos(wind − number × 10), the runway's number standing
// in for its magnetic heading against the METAR's true wind (D-278). No wind, calm, variable or a tie gives the
// first; gusts are ignored. No candidates gives "".
std::string pickRunway(const std::vector<std::string>& candidates, const std::optional<Wind>& wind);

// The text of an {"error": "..."} answer (a wrong key, a server error), or "" when there's none.
std::string atisError(std::string_view json);

// "9R" → "09R"; "" for anything that isn't 1-2 digits and an optional L, R or C.
std::string normalizeRunway(std::string_view runway);

// ---- During the flight (D-123): the ATIS and the ATC log, for milestone 10's analysis ----

std::string getWxUrl(std::string_view apiKey, std::string_view icao);  // one airport
std::string commsHistoryUrl(std::string_view apiKey);                  // getCommsHistory, no since_id (D-127)

// One airport's ATIS from getWX's live fields (letter is "current", text is "atis"). Numbers come back as text.
struct Atis {
    std::string icao, letter, text, metar, altimeter, departing, arriving;
};
// nullopt for an error, an answer that isn't getWX's, or an airport not in it.
std::optional<Atis> parseAtis(std::string_view json, std::string_view icao);

// getCommsHistory's answer: SayIntentions' flight id and each exchange as it came (logged verbatim).
struct CommsHistory {
    std::string flightId;
    std::vector<nlohmann::json> entries;
};
std::optional<CommsHistory> parseCommsHistory(std::string_view json);

// ---- The arrival gate (milestone 9, D-141, D-147) ----

// The SayIntentions client's own status data on this PC; no key needed. It holds the pilot's api_key and email, so
// only the fields below are ever kept.
inline constexpr const char* kSiFlightJsonUrl = "http://localhost:43117/flightJSON";

struct SiFlight {
    std::string destination, assignedGate, arrivingRunway;  // runway normalized ("09"), "" if none
    std::optional<double> gateLat, gateLon;
};
// flight_details.current_flight's flight_destination, assigned_gate, assigned_gate_lat/lon (strings), and
// flight_plan_arriving_runway, else flight_details.atc.approach.runway. nullopt without current_flight.
std::optional<SiFlight> parseSiFlight(std::string_view json);

std::string assignGateUrl(std::string_view apiKey, std::string_view gate, std::string_view icao);
std::string getParkingUrl(std::string_view apiKey);
std::optional<std::string> parseAssignedGate(std::string_view json);  // assigned_gate_name

struct SiParking {
    std::string name;
    double lat = 0, lon = 0;
};
std::optional<SiParking> parseParking(std::string_view json);  // getParking's "parking"

// ---- setVar (the seat-belt announcement, D-277, D-296) ----

// GET .../sapi/setVar?api_key=&var=&value=&category= ("L" is the documented default).
std::string setVarUrl(std::string_view apiKey, std::string_view var, std::string_view value, std::string_view category);
// The same URL for the log, with "<redacted>" for the key.
std::string setVarUrlForLog(std::string_view var, std::string_view value, std::string_view category);
// `text` with every non-empty key replaced by "<redacted>": for anything logged that could echo a key.
std::string redactKeys(std::string text, const std::vector<std::string>& keys);

}  // namespace blocktime
