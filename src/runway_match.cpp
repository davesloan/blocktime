// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "runway_match.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "geo.h"

namespace blocktime {

namespace {

constexpr double kDegToRad = std::numbers::pi / 180.0;
constexpr double kMetersPerDeg = 6371000.0 * kDegToRad;  // the same Earth as distanceMeters()

struct EastNorth {
    double e = 0, n = 0;
};

// A flat projection around (lat0, lon0): plenty for the few kilometres of an airport.
EastNorth project(double lat, double lon, double lat0, double lon0) {
    return {(lon - lon0) * std::cos(lat0 * kDegToRad) * kMetersPerDeg, (lat - lat0) * kMetersPerDeg};
}

double angleBetween(double a, double b) { return std::abs(std::fmod(a - b + 540.0, 360.0) - 180.0); }

nlohmann::json pavementJson(const Pavement& p) { return {{"length_m", p.lengthM}, {"enable", p.enable}}; }

std::optional<Pavement> pavementFrom(const nlohmann::json& j, const char* key) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_object()) return std::nullopt;
    return Pavement{it->value("length_m", 0.0), it->value("enable", 0)};
}

void addThresholds(nlohmann::json& j, const Runway& r) {
    if (r.primaryThreshold) j["primary_threshold"] = pavementJson(*r.primaryThreshold);
    if (r.secondaryThreshold) j["secondary_threshold"] = pavementJson(*r.secondaryThreshold);
}

void readThresholds(Runway& r, const nlohmann::json& j) {
    if (auto p = pavementFrom(j, "primary_threshold")) r.primaryThreshold = p;
    if (auto p = pavementFrom(j, "secondary_threshold")) r.secondaryThreshold = p;
}

}  // namespace

std::string runwayEndName(int number, int designator) {
    std::string s = (number < 10 ? "0" : "") + std::to_string(number);
    switch (designator) {
        case 1: return s + "L";
        case 2: return s + "R";
        case 3: return s + "C";
        default: return s;
    }
}

RunwayName nameRunway(const std::vector<AirportRunways>& airports, const std::vector<RollPoint>& roll) {
    RunwayName best;
    if (roll.size() < 2) return best;
    const RollPoint& a = roll.front();
    const RollPoint& b = roll.back();
    if (distanceMeters(a.lat, a.lon, b.lat, b.lon) < kRunwayMinRollM) return best;
    const EastNorth d = project(b.lat, b.lon, a.lat, a.lon);
    const double track = std::fmod(std::atan2(d.e, d.n) / kDegToRad + 360.0, 360.0);

    double bestOffset = kRunwayMaxOffCentrelineM;
    for (const AirportRunways& airport : airports) {
        for (const Runway& r : airport.runways) {
            struct End {
                double heading;
                int number, designator;
                bool primary;
            };
            for (const End& end : {End{r.headingDeg, r.primaryNumber, r.primaryDesignator, true},
                                   End{std::fmod(r.headingDeg + 180.0, 360.0), r.secondaryNumber,
                                       r.secondaryDesignator, false}}) {
                const double offHeading = angleBetween(track, end.heading);
                if (offHeading > kRunwayMaxOffHeadingDeg) continue;
                const double h = end.heading * kDegToRad;
                double sum = 0;
                for (const RollPoint& p : roll) {
                    const EastNorth q = project(p.lat, p.lon, r.lat, r.lon);
                    sum += std::abs(q.e * std::cos(h) - q.n * std::sin(h));
                }
                const double offset = sum / static_cast<double>(roll.size());
                if (offset > bestOffset) continue;
                bestOffset = offset;
                best = {airport.icao, runwayEndName(end.number, end.designator), offset, offHeading, r, end.primary};
            }
        }
    }
    return best;
}

nlohmann::json toJson(const AirportRunways& airport) {
    nlohmann::json runways = nlohmann::json::array();
    for (const Runway& r : airport.runways) {
        runways.push_back({{"lat", r.lat},
                           {"lon", r.lon},
                           {"heading", r.headingDeg},
                           {"length_m", r.lengthM},
                           {"width_m", r.widthM},
                           {"primary_number", r.primaryNumber},
                           {"primary_designator", r.primaryDesignator},
                           {"secondary_number", r.secondaryNumber},
                           {"secondary_designator", r.secondaryDesignator}});
        addThresholds(runways.back(), r);
    }
    return {{"icao", airport.icao}, {"runways", runways}};
}

std::optional<TouchdownSpot> touchdownSpot(const Runway& r, bool primaryEnd, double lat, double lon) {
    const auto displaced = displacedThresholdM(r, primaryEnd);
    if (!displaced) return std::nullopt;
    const double h = (primaryEnd ? r.headingDeg : r.headingDeg + 180.0) * kDegToRad;
    const EastNorth q = project(lat, lon, r.lat, r.lon);
    const double along = q.e * std::sin(h) + q.n * std::cos(h);  // from the centre, along the landing direction
    const double threshold = -r.lengthM / 2.0 + *displaced;
    const TouchdownSpot spot{along - threshold, q.e * std::cos(h) - q.n * std::sin(h)};
    if (std::abs(spot.offCentrelineM) > kRunwayMaxOffCentrelineM || spot.pastThresholdM < -kTouchdownMaxShortM ||
        along > r.lengthM / 2.0) {
        return std::nullopt;
    }
    return spot;
}

std::optional<double> displacedThresholdM(const Runway& r, bool primaryEnd) {
    const std::optional<Pavement>& t = primaryEnd ? r.primaryThreshold : r.secondaryThreshold;
    if (!t) return std::nullopt;
    return std::max(0.0, t->lengthM);  // ENABLE reads 0 in MSFS 2020 even where LENGTH is set (D-266)
}

nlohmann::json thresholdsJson(const AirportRunways& airport) {
    nlohmann::json runways = nlohmann::json::array();
    for (const Runway& r : airport.runways) {
        if (!r.primaryThreshold && !r.secondaryThreshold) continue;
        nlohmann::json j = {{"primary_number", r.primaryNumber},
                            {"primary_designator", r.primaryDesignator},
                            {"secondary_number", r.secondaryNumber},
                            {"secondary_designator", r.secondaryDesignator}};
        addThresholds(j, r);
        runways.push_back(std::move(j));
    }
    return {{"icao", airport.icao}, {"runways", runways}};
}

void mergeThresholds(AirportRunways& into, const nlohmann::json& airportThresholds) {
    for (const auto& j : airportThresholds.value("runways", nlohmann::json::array())) {
        for (Runway& r : into.runways) {
            if (r.primaryNumber != j.value("primary_number", -1) ||
                r.primaryDesignator != j.value("primary_designator", -1) ||
                r.secondaryNumber != j.value("secondary_number", -1) ||
                r.secondaryDesignator != j.value("secondary_designator", -1)) {
                continue;
            }
            readThresholds(r, j);
            break;
        }
    }
}

AirportRunways airportRunwaysFromJson(const nlohmann::json& j) {
    AirportRunways a;
    a.icao = j.value("icao", "");
    for (const auto& r : j.value("runways", nlohmann::json::array())) {
        Runway w;
        w.lat = r.value("lat", 0.0);
        w.lon = r.value("lon", 0.0);
        w.headingDeg = r.value("heading", 0.0);
        w.lengthM = r.value("length_m", 0.0);
        w.widthM = r.value("width_m", 0.0);
        w.primaryNumber = r.value("primary_number", 0);
        w.primaryDesignator = r.value("primary_designator", 0);
        w.secondaryNumber = r.value("secondary_number", 0);
        w.secondaryDesignator = r.value("secondary_designator", 0);
        readThresholds(w, r);
        a.runways.push_back(w);
    }
    return a;
}

}  // namespace blocktime
