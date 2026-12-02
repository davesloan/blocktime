// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "journey_rules.h"

#include <format>

#include "geo.h"

namespace blocktime {

namespace {

void setError(std::string* error, std::string message) {
    if (error) *error = std::move(message);
}

}  // namespace

double legDistanceNm(const PlannedLeg& leg) {
    return distanceMeters(leg.originLat, leg.originLon, leg.destLat, leg.destLon) / 1852.0;
}

double legCourseDeg(const PlannedLeg& leg) {
    return initialCourseDeg(leg.originLat, leg.originLon, leg.destLat, leg.destLon);
}

JourneyCheck checkJourney(std::string_view startIcao, const std::vector<PlannedLeg>& legs) {
    JourneyCheck check;
    check.legs = static_cast<int>(legs.size());
    bool chained = !legs.empty();
    std::string_view at = startIcao;
    for (const PlannedLeg& leg : legs) {
        check.totalNm += legDistanceNm(leg);
        chained = chained && leg.originIcao == at;
        at = leg.destinationIcao;
    }
    check.enoughLegs = check.legs >= kJourneyMinLegs;
    check.farEnough = check.totalNm >= kJourneyMinNm;
    check.closesLoop = chained && at == startIcao;
    check.firstNotConnecting = legs.empty() || !legs.front().connecting;
    return check;
}

bool oddCourse(double courseDeg) { return courseDeg >= 0 && courseDeg < 180; }

std::optional<std::vector<int>> assignFlightNumbers(int first, SkippedDigits skip,
                                                    const std::vector<double>& coursesDeg, std::size_t from,
                                                    int after, std::string* error) {
    if (first < kJourneyFirstNumberMin || first > kJourneyNumberMax) {
        setError(error, "The starting flight number must be 100 to 9999.");
        return std::nullopt;
    }
    std::vector<int> numbers;
    int previous = from == 0 ? first - 1 : after;
    for (std::size_t i = from; i < coursesDeg.size(); ++i) {
        const int leg = static_cast<int>(i) + 1;
        const bool odd = oddCourse(coursesDeg[i]);
        bool any = false;
        for (int d = odd ? 1 : 0; d < 10; d += 2) any = any || !skip.test(static_cast<std::size_t>(d));
        if (!any) {
            setError(error, std::format("Every {} last digit is skipped, and leg {} needs one.", odd ? "odd" : "even", leg));
            return std::nullopt;
        }
        int n = previous + 1;
        while (n <= kJourneyNumberMax && ((n % 2 == 1) != odd || skip.test(static_cast<std::size_t>(n % 10)))) ++n;
        if (n > kJourneyNumberMax) {
            setError(error, std::format("Leg {}'s flight number would pass 9999.", leg));
            return std::nullopt;
        }
        numbers.push_back(n);
        previous = n;
    }
    return numbers;
}

}  // namespace blocktime
