// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Names the runway a takeoff or landing roll used, from the sim's runways (facility data). It only names: the offsets
// are information for the log and never count toward any score (D-122, D-126). The method was checked on the probe
// flights' rolls (docs/notes/probe-flight.md, results item 4).

#pragma once

#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace blocktime {

// A RUNWAY child of type PAVEMENT as the sim's facility data gives it (D-262): its LENGTH in metres and ENABLE.
struct Pavement {
    double lengthM = 0;
    int enable = 0;
};

// One runway as the sim's facility data gives it.
struct Runway {
    double lat = 0, lon = 0;  // its centre
    double headingDeg = 0;    // true, the primary end's
    double lengthM = 0, widthM = 0;
    int primaryNumber = 0, primaryDesignator = 0, secondaryNumber = 0, secondaryDesignator = 0;
    // PRIMARY_THRESHOLD and SECONDARY_THRESHOLD, from their own request (D-262); nullopt: not read.
    std::optional<Pavement> primaryThreshold, secondaryThreshold;
};

// How far that end's landing threshold is displaced from the runway's end, in metres: the PAVEMENT record's LENGTH,
// whatever ENABLE says (MSFS 2020 reads ENABLE 0 everywhere, D-266). nullopt when it wasn't read. The runway's LENGTH
// includes it (SDK).
std::optional<double> displacedThresholdM(const Runway& r, bool primaryEnd);

struct AirportRunways {
    std::string icao;
    std::vector<Runway> runways;
};

struct RollPoint {
    double lat = 0, lon = 0;
};

struct RunwayName {
    std::string icao, runway;  // runway "14R"; "" = none fits
    double offCentrelineM = 0, offHeadingDeg = 0;
    std::optional<Runway> matched;  // the runway named, and which of its ends (D-262)
    bool primaryEnd = true;
};

// Where the wheels touched (D-262): along the landing direction from the landing threshold (negative: short of it),
// and sideways from the centreline, right of the landing direction positive.
struct TouchdownSpot {
    double pastThresholdM = 0, offCentrelineM = 0;
};

// The landing threshold is the runway's end (its centre less half its LENGTH along the landing heading) moved in by
// that end's displaced threshold. nullopt when that end's threshold wasn't read, or when the point isn't on that runway
// (more than kRunwayMaxOffCentrelineM to the side, more than kTouchdownMaxShortM short, or past its far end): a
// touch-and-go elsewhere or a wrong match must not be stored as measured.
std::optional<TouchdownSpot> touchdownSpot(const Runway& r, bool primaryEnd, double lat, double lon);

inline constexpr double kRunwayMaxOffHeadingDeg = 20.0;  // D-126
inline constexpr double kRunwayMaxOffCentrelineM = 75.0;
inline constexpr double kRunwayMinRollM = 300.0;
inline constexpr double kTouchdownMaxShortM = 1000.0;

// The designator is 0 none, 1 L, 2 R, 3 C; the number is zero-padded to two digits ("03", "10R").
std::string runwayEndName(int number, int designator);

// The runway end whose heading is within 20° of the roll's track and whose centreline the roll's points are nearest,
// at most 75 m away on average. Fewer than 2 points, or a roll under 300 m, names nothing.
RunwayName nameRunway(const std::vector<AirportRunways>& airports, const std::vector<RollPoint>& roll);

// The airport_thresholds event's data (D-262): {"icao", "runways": [{primary_number, primary_designator,
// secondary_number, secondary_designator, "primary_threshold": {"length_m", "enable"}, "secondary_threshold": {...}}]},
// only the runways with a threshold read. Merging matches runways on their four numbers and ignores the rest.
nlohmann::json thresholdsJson(const AirportRunways& airport);
void mergeThresholds(AirportRunways& into, const nlohmann::json& airportThresholds);

// The airport_runways event's data: {"icao", "runways": [{lat, lon, heading, length_m, width_m, primary_number,
// primary_designator, secondary_number, secondary_designator}]}.
nlohmann::json toJson(const AirportRunways& airport);
AirportRunways airportRunwaysFromJson(const nlohmann::json& j);

}  // namespace blocktime
