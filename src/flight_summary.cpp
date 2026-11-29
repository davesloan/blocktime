// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "flight_summary.h"

#include <cmath>
#include <cstdlib>
#include <format>

#include <nlohmann/json.hpp>

#include "leasing.h"
#include "local_time.h"
#include "money.h"

namespace blocktime {

namespace {

constexpr const char* kMinus = "−";

std::string hMm(long long seconds) {
    const long long minutes = seconds / 60;
    return std::format("{}:{:02}", minutes / 60, minutes % 60);
}

// "+4m", "−3m", "on plan".
std::string signedDelta(long long delta, const char* unit) {
    if (delta == 0) return "on plan";
    return std::format("{}{}{}", delta > 0 ? "+" : kMinus, formatNumber(std::abs(delta)), unit);
}

// SimBrief writes numbers as strings ("300"); a number is read too. nullopt when missing or not a number.
std::optional<int> ofpNumber(const nlohmann::json& ofp, const char* section, const char* key) {
    const auto s = ofp.find(section);
    if (s == ofp.end() || !s->is_object()) return std::nullopt;
    const auto v = s->find(key);
    if (v == s->end()) return std::nullopt;
    if (v->is_number()) return static_cast<int>(std::lround(v->get<double>()));
    if (!v->is_string()) return std::nullopt;
    try {
        return std::stoi(v->get<std::string>());
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

}  // namespace

std::optional<PlanFacts> flightPlanFacts(db::Database& db, std::string_view logFlightId) {
    db::Statement q(db, "SELECT p.est_block_s, p.enroute_burn_lb, p.cruise_altitude_ft, p.ofp_json FROM flight_plan p"
                        " JOIN flight f USING (flight_id) WHERE f.log_flight_id = ?");
    q.bind(1, logFlightId);
    if (!q.next()) return std::nullopt;
    PlanFacts p;
    p.estBlockS = q.integer(0);
    p.cruiseAltitudeFt = static_cast<int>(q.integer(2));
    const nlohmann::json ofp = nlohmann::json::parse(q.text(3), nullptr, false);
    if (!ofp.is_discarded()) {
        if (const auto taxi = ofpNumber(ofp, "fuel", "taxi")) p.burnLb = static_cast<int>(q.integer(1)) + *taxi;
    }
    return p;
}

std::vector<Readout> summaryReadouts(const FlightView& f, const std::optional<PlanFacts>& plan,
                                     std::optional<double> distanceNm) {
    Readout block{"BLOCK", hMm(f.blockS), "", "", false};
    if (plan && plan->estBlockS > 0) {
        const long long delta = std::llround((f.blockS - plan->estBlockS) / 60.0);
        block.sub = "plan " + hMm(plan->estBlockS) + " · " + signedDelta(delta, "m");
        block.over = delta > 0;
    }
    const int used = f.fuelOutLb - f.fuelInLb;
    Readout fuel{"FUEL USED", formatNumber(used), "lb", "", false};
    if (plan && plan->burnLb) {
        fuel.sub = "plan " + formatNumber(*plan->burnLb) + " · " + signedDelta(used - *plan->burnLb, "");
        fuel.over = used > *plan->burnLb;
    }
    Readout times{"OUT · IN", localClock(f.blockOutAt) + " · " + localClock(f.blockInAt), "", "", false};
    std::string sub;
    if (plan && plan->cruiseAltitudeFt > 0) {
        sub = plan->cruiseAltitudeFt >= 18000 ? std::format("FL{}", plan->cruiseAltitudeFt / 100)
                                              : formatNumber(plan->cruiseAltitudeFt) + " ft";
    }
    if (distanceNm && *distanceNm >= 0) {
        sub += (sub.empty() ? "" : " · ") + formatNumber(std::llround(*distanceNm)) + " nm";
    }
    times.sub = sub;
    return {block, fuel, times};
}

Progress progressFor(double hoursBefore, double hoursAfter) {
    Progress p;
    p.hoursBefore = hoursBefore;
    p.hoursAfter = hoursAfter;
    const int open = slotsEarned(hoursAfter);
    p.allOpen = open >= kMaxSlots;
    p.slotFromHours = hoursForSlot(open);
    p.nextSlot = p.allOpen ? open : open + 1;
    p.nextSlotHours = p.allOpen ? p.slotFromHours : hoursForSlot(open + 1);
    return p;
}

std::string progressHoursText(const Progress& p) { return std::format("{:.1f} h flown", p.hoursAfter); }

std::string progressShareText(const Progress& p) { return std::format("+{:.1f}", p.hoursAfter - p.hoursBefore); }

std::string progressSlotText(const Progress& p) {
    if (p.allOpen) return std::format("All {} slots open", kMaxSlots);
    return std::format("slot {} at {:.0f} h", p.nextSlot, p.nextSlotHours);
}

}  // namespace blocktime
