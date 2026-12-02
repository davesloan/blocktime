// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey's rules and its generated flight numbers (docs/journeys.md, D-307): plain functions, no database.

#pragma once

#include <bitset>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace blocktime {

inline constexpr int kJourneyMinLegs = 4;
inline constexpr double kJourneyMinNm = 2000;
inline constexpr int kJourneyFirstNumberMin = 100;
inline constexpr int kJourneyNumberMax = 9999;

struct PlannedLeg {
    std::string originIcao, destinationIcao;
    double originLat = 0, originLon = 0, destLat = 0, destLon = 0;
    bool connecting = false;
};

struct JourneyCheck {
    int legs = 0;
    double totalNm = 0;  // the sum of the legs' great-circle distances
    bool enoughLegs = false, farEnough = false, closesLoop = false, firstNotConnecting = true;
    bool ok() const { return enoughLegs && farEnough && closesLoop && firstNotConnecting; }
};

// The rules for the whole loop: at least 4 legs and 2,000 nm, each leg starting where the last ended (leg 1 at the
// start), the last ending at the start, and leg 1 not connecting.
JourneyCheck checkJourney(std::string_view startIcao, const std::vector<PlannedLeg>& legs);

double legDistanceNm(const PlannedLeg& leg);
double legCourseDeg(const PlannedLeg& leg);

using SkippedDigits = std::bitset<10>;  // bit d set: no leg number ends in d

bool oddCourse(double courseDeg);  // 0 <= course < 180: an odd flight number (14 CFR 91.159's east/west split)

// Numbers for legs[from..] (the result covers those legs only): legs[from] gets the lowest valid number > `after`
// (or >= `first` when from == 0), each later leg the lowest valid number above the previous one. Valid: the parity
// of its course, a last digit not skipped, at most 9999. nullopt with a message naming the leg when there's none.
std::optional<std::vector<int>> assignFlightNumbers(int first, SkippedDigits skip,
                                                    const std::vector<double>& coursesDeg, std::size_t from,
                                                    int after, std::string* error);

}  // namespace blocktime
