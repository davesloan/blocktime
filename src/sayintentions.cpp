// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "sayintentions.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include <nlohmann/json.hpp>

#include "url.h"

namespace blocktime {

namespace {

using nlohmann::json;

// A field as text, whether SayIntentions sent a string or a number this time.
std::string field(const json& airport, const char* name) {
    const auto f = airport.find(name);
    if (f == airport.end()) return {};
    if (f->is_string()) return f->get<std::string>();
    if (f->is_number_integer()) return std::to_string(f->get<long long>());
    if (f->is_number_float()) return f->dump();
    return {};
}

std::vector<std::string> listRunways(const std::string& list) {
    std::vector<std::string> out;
    std::size_t start = 0;
    while (start <= list.size()) {
        const std::size_t comma = std::min(list.find(',', start), list.size());
        if (std::string runway = normalizeRunway(list.substr(start, comma - start)); !runway.empty()) {
            out.push_back(runway);
        }
        start = comma + 1;
    }
    return out;
}

std::string runwayFor(const json& root, std::string_view icao, const char* listField, RunwayUse use) {
    const auto airports = root.find("airports");
    if (airports == root.end() || !airports->is_array()) return {};
    for (const json& a : *airports) {
        if (!a.is_object() || field(a, "airport") != icao) continue;
        std::vector<std::string> candidates = atisRunwaysInUse(field(a, "atis"), use);
        if (candidates.empty()) candidates = listRunways(field(a, listField));
        if (candidates.empty()) candidates = listRunways(field(a, "active_runway"));
        return pickRunway(candidates, metarWind(field(a, "metar")));
    }
    return {};
}

}  // namespace

std::string getWxUrl(std::string_view apiKey, std::string_view origin, std::string_view destination) {
    return "https://apipri.sayintentions.ai/sapi/getWX?api_key=" + percentEncode(apiKey) + "&icao=" +
           percentEncode(origin) + "," + percentEncode(destination);
}

AtisRunways parseAtisRunways(std::string_view body, std::string_view origin, std::string_view destination) {
    const json root = json::parse(body, nullptr, false);
    if (root.is_discarded() || !root.is_object()) return {};
    return {runwayFor(root, origin, "active_runways_departing", RunwayUse::Departing),
            runwayFor(root, destination, "active_runways_arriving", RunwayUse::Arriving)};
}

std::string pickRunway(const std::vector<std::string>& candidates, const std::optional<Wind>& wind) {
    if (candidates.empty()) return {};
    if (!wind || wind->calm || wind->variable || wind->speedKt <= 0) return candidates.front();
    const auto headwind = [&](const std::string& runway) {
        const double heading = std::stoi(runway.substr(0, 2)) * 10.0;
        return wind->speedKt * std::cos((wind->directionDeg - heading) * std::numbers::pi / 180.0);
    };
    std::string best = candidates.front();
    double bestHeadwind = headwind(best);
    for (const std::string& r : candidates) {
        if (const double h = headwind(r); h > bestHeadwind + 1e-9) {
            best = r;
            bestHeadwind = h;
        }
    }
    return best;
}

std::string getWxUrl(std::string_view apiKey, std::string_view icao) {
    return "https://apipri.sayintentions.ai/sapi/getWX?api_key=" + percentEncode(apiKey) + "&icao=" +
           percentEncode(icao);
}

std::string commsHistoryUrl(std::string_view apiKey) {
    return "https://apipri.sayintentions.ai/sapi/getCommsHistory?api_key=" + percentEncode(apiKey);
}

std::optional<Atis> parseAtis(std::string_view body, std::string_view icao) {
    const json root = json::parse(body, nullptr, false);
    if (root.is_discarded() || !root.is_object()) return std::nullopt;
    const auto airports = root.find("airports");
    if (airports == root.end() || !airports->is_array()) return std::nullopt;
    for (const json& a : *airports) {
        if (!a.is_object() || field(a, "airport") != icao) continue;
        return Atis{std::string(icao),        field(a, "current"),  field(a, "atis"),
                    field(a, "metar"),        field(a, "altimeter"), field(a, "active_runways_departing"),
                    field(a, "active_runways_arriving")};
    }
    return std::nullopt;
}

std::optional<CommsHistory> parseCommsHistory(std::string_view body) {
    const json root = json::parse(body, nullptr, false);
    if (root.is_discarded() || !root.is_object()) return std::nullopt;
    const auto history = root.find("comm_history");
    if (history == root.end() || !history->is_array()) return std::nullopt;
    CommsHistory h;
    h.flightId = field(root, "flight_id");
    for (const json& e : *history)
        if (e.is_object()) h.entries.push_back(e);
    return h;
}

std::string atisError(std::string_view body) {
    const json root = json::parse(body, nullptr, false);
    if (root.is_discarded() || !root.is_object()) return {};
    const auto e = root.find("error");
    return e != root.end() && e->is_string() ? e->get<std::string>() : std::string();
}

std::string normalizeRunway(std::string_view runway) {
    while (!runway.empty() && runway.front() == ' ') runway.remove_prefix(1);
    while (!runway.empty() && runway.back() == ' ') runway.remove_suffix(1);
    std::size_t digits = 0;
    while (digits < runway.size() && runway[digits] >= '0' && runway[digits] <= '9') ++digits;
    if (digits < 1 || digits > 2) return {};
    const std::string_view rest = runway.substr(digits);
    if (rest.size() > 1 || (rest.size() == 1 && rest != "L" && rest != "R" && rest != "C")) return {};
    return (digits == 1 ? "0" : "") + std::string(runway);
}

namespace {

std::optional<double> number(const json& j, const char* name) {
    const auto f = j.find(name);
    if (f == j.end()) return std::nullopt;
    if (f->is_number()) return f->get<double>();
    if (!f->is_string()) return std::nullopt;
    try {
        return std::stod(f->get<std::string>());
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

const json* child(const json& j, const char* name) {
    const auto f = j.find(name);
    return f != j.end() && f->is_object() ? &*f : nullptr;
}

}  // namespace

std::optional<SiFlight> parseSiFlight(std::string_view body) {
    const json root = json::parse(body, nullptr, false);
    if (root.is_discarded() || !root.is_object()) return std::nullopt;
    const json* details = child(root, "flight_details");
    const json* current = details ? child(*details, "current_flight") : nullptr;
    if (!current) return std::nullopt;
    SiFlight f;
    f.destination = field(*current, "flight_destination");
    f.assignedGate = field(*current, "assigned_gate");
    f.gateLat = number(*current, "assigned_gate_lat");
    f.gateLon = number(*current, "assigned_gate_lon");
    f.arrivingRunway = normalizeRunway(field(*current, "flight_plan_arriving_runway"));
    if (f.arrivingRunway.empty()) {
        const json* atc = child(*details, "atc");
        const json* approach = atc ? child(*atc, "approach") : nullptr;
        if (approach) f.arrivingRunway = normalizeRunway(field(*approach, "runway"));
    }
    return f;
}

std::string assignGateUrl(std::string_view apiKey, std::string_view gate, std::string_view icao) {
    return "https://apipri.sayintentions.ai/sapi/assignGate?api_key=" + percentEncode(apiKey) + "&gate=" +
           percentEncode(gate) + "&airport=" + percentEncode(icao);
}

namespace {

std::string setVarQuery(std::string_view var, std::string_view value, std::string_view category) {
    return "&var=" + percentEncode(var) + "&value=" + percentEncode(value) + "&category=" + percentEncode(category);
}

constexpr const char* kSetVarBase = "https://apipri.sayintentions.ai/sapi/setVar?api_key=";

}  // namespace

std::string setVarUrl(std::string_view apiKey, std::string_view var, std::string_view value, std::string_view category) {
    return kSetVarBase + percentEncode(apiKey) + setVarQuery(var, value, category);
}

std::string setVarUrlForLog(std::string_view var, std::string_view value, std::string_view category) {
    return kSetVarBase + std::string("<redacted>") + setVarQuery(var, value, category);
}

std::string redactKeys(std::string text, const std::vector<std::string>& keys) {
    for (const std::string& key : keys) {
        if (key.empty()) continue;
        for (std::size_t at = text.find(key); at != std::string::npos; at = text.find(key, at + 10)) {
            text.replace(at, key.size(), "<redacted>");
        }
    }
    return text;
}

std::string getParkingUrl(std::string_view apiKey) {
    return "https://apipri.sayintentions.ai/sapi/getParking?api_key=" + percentEncode(apiKey);
}

std::optional<std::string> parseAssignedGate(std::string_view body) {
    const json root = json::parse(body, nullptr, false);
    if (root.is_discarded() || !root.is_object()) return std::nullopt;
    const std::string name = field(root, "assigned_gate_name");
    if (name.empty()) return std::nullopt;
    return name;
}

std::optional<SiParking> parseParking(std::string_view body) {
    const json root = json::parse(body, nullptr, false);
    if (root.is_discarded() || !root.is_object()) return std::nullopt;
    const json* parking = child(root, "parking");
    if (!parking) return std::nullopt;
    SiParking p;
    p.name = field(*parking, "name");
    p.lat = number(*parking, "lat").value_or(0);
    p.lon = number(*parking, "lon").value_or(0);
    if (p.name.empty()) return std::nullopt;
    return p;
}

}  // namespace blocktime
