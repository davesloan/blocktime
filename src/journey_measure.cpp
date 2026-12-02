// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "journey_measure.h"

#include <map>
#include <string>

namespace blocktime {

namespace {

// The mean of the values the legs have, skipping connecting legs when `skipConnecting`; nullopt with none.
std::optional<double> meanOf(const std::vector<LegServices>& legs, std::optional<double> LegServices::* field,
                             bool skipConnecting) {
    double sum = 0;
    int n = 0;
    for (const LegServices& leg : legs) {
        if ((skipConnecting && leg.connecting) || !(leg.*field)) continue;
        sum += *(leg.*field);
        ++n;
    }
    if (n == 0) return std::nullopt;
    return sum / n;
}

ServiceMinutes measured(const std::optional<double>& value, const std::optional<double>& mean, int fallback) {
    if (value) return {*value, false};
    return {mean ? *mean : static_cast<double>(fallback), true};
}

}  // namespace

std::vector<std::array<ServiceMinutes, 4>> fillServiceGaps(const std::vector<LegServices>& legs,
                                                           const GroundMinutes& fallback) {
    const auto deboarding = meanOf(legs, &LegServices::deboardingBefore, true);
    const auto catering = meanOf(legs, &LegServices::catering, false);
    const auto boarding = meanOf(legs, &LegServices::boarding, true);
    // Minutes per lb: refuelling time grows with the fuel added, so a leg's gap is its fuel at the others' rate.
    double rateSum = 0;
    int rates = 0;
    for (const LegServices& leg : legs) {
        if (!leg.refuelling || *leg.refuelling <= 0 || leg.fuelAddedLb <= 0) continue;
        rateSum += *leg.refuelling / leg.fuelAddedLb;
        ++rates;
    }

    std::vector<std::array<ServiceMinutes, 4>> filled;
    filled.reserve(legs.size());
    for (const LegServices& leg : legs) {
        std::array<ServiceMinutes, 4> s{};
        if (!leg.connecting) {
            s[kDeboardingBefore] = measured(leg.deboardingBefore, deboarding, fallback.deboarding);
            s[kBoarding] = measured(leg.boarding, boarding, fallback.boarding);
        }
        s[kCatering] = measured(leg.catering, catering, fallback.catering);
        if (leg.refuelling) {
            s[kRefuelling] = {*leg.refuelling, false};
        } else if (leg.fuelAddedLb <= 0) {
            s[kRefuelling] = {0, false};  // nothing to refuel
        } else if (rates > 0) {
            s[kRefuelling] = {rateSum / rates * leg.fuelAddedLb, true};
        } else {
            s[kRefuelling] = {static_cast<double>(fallback.refuelling), true};
        }
        filled.push_back(s);
    }
    return filled;
}

namespace {

// Whole seconds from instant column `from` to `to`, in SQL.
std::string seconds(const std::string& from, const std::string& to) {
    return "CAST(round((julianday(" + to + ") - julianday(" + from + ")) * 86400) AS INTEGER)";
}

int secondsBetween(db::Database& db, std::int64_t flightId, const char* from, const char* to) {
    // The first time each phase started; 0 when either is missing.
    db::Statement q(db, "SELECT " + seconds("a", "b") +
                            " FROM (SELECT (SELECT MIN(started_at) FROM flight_phase WHERE flight_id = ?1 AND phase = ?2)"
                            " AS a, (SELECT MIN(started_at) FROM flight_phase WHERE flight_id = ?1 AND phase = ?3) AS b)");
    q.bind(1, flightId);
    q.bind(2, std::string(from));
    q.bind(3, std::string(to));
    return q.next() && !q.isNull(0) ? static_cast<int>(q.integer(0)) : 0;
}

// Each service's total minutes on a flight.
std::map<std::string, double> serviceMinutes(db::Database& db, std::int64_t flightId) {
    db::Statement q(db, "SELECT service, SUM(" + seconds("started_at", "ended_at") +
                            ") / 60.0 FROM flight_service WHERE flight_id = ? GROUP BY service");
    q.bind(1, flightId);
    std::map<std::string, double> out;
    while (q.next()) out[q.text(0)] = q.real(1);
    return out;
}

std::optional<double> find(const std::map<std::string, double>& m, const char* key) {
    const auto it = m.find(key);
    if (it == m.end()) return std::nullopt;
    return it->second;
}

}  // namespace

std::vector<LegMeasurement> measureJourney(db::Database& db, const JourneyView& journey, const GroundMinutes& fallback) {
    std::vector<LegMeasurement> out;
    std::vector<LegServices> services;
    const std::size_t n = journey.legs.size();
    for (std::size_t i = 0; i < n; ++i) {
        const JourneyLegView& leg = journey.legs[i];
        if (!leg.flightId) continue;
        LegMeasurement m;
        m.journeyLegId = leg.id;
        m.flightId = *leg.flightId;
        m.distanceNm = leg.distanceNm;
        db::Statement f(db, "SELECT " + seconds("block_out_at", "block_in_at") +
                                ", fuel_out_lb - fuel_in_lb, max(0, fuel_out_lb - fuel_on_record_lb), cargo_lb,"
                                " (SELECT COALESCE(SUM(passengers), 0) FROM flight_cabin c WHERE c.flight_id ="
                                " flight.flight_id) FROM flight WHERE flight_id = ?");
        f.bind(1, m.flightId);
        if (f.next()) {
            m.blockS = static_cast<int>(f.integer(0));
            m.fuelUsedLb = static_cast<int>(f.integer(1));
            m.fuelAddedLb = static_cast<int>(f.integer(2));
            m.cargoLb = static_cast<int>(f.integer(3));
            m.passengers = static_cast<int>(f.integer(4));
        }
        m.taxiOutS = secondsBetween(db, m.flightId, "taxi_out", "takeoff");
        m.taxiInS = secondsBetween(db, m.flightId, "taxi_in", "arrived");
        m.airborneS = secondsBetween(db, m.flightId, "takeoff", "landing");
        out.push_back(m);

        const auto own = serviceMinutes(db, m.flightId);
        LegServices s;
        s.connecting = leg.connecting;
        s.fuelAddedLb = m.fuelAddedLb;
        s.catering = find(own, "catering");
        s.refuelling = find(own, "refuelling");
        s.boarding = find(own, "boarding");
        // The previous leg in loop order (leg 1's is the last leg), whenever it was flown.
        const JourneyLegView& previous = journey.legs[(i + n - 1) % n];
        if (previous.flightId) s.deboardingBefore = find(serviceMinutes(db, *previous.flightId), "deboarding");
        services.push_back(s);
    }
    const auto filled = fillServiceGaps(services, fallback);
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i].deboardingBefore = filled[i][kDeboardingBefore];
        out[i].catering = filled[i][kCatering];
        out[i].refuelling = filled[i][kRefuelling];
        out[i].boarding = filled[i][kBoarding];
    }
    return out;
}

}  // namespace blocktime
