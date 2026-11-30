// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "settled_money.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>

#include "accepted_breakdown.h"
#include "dispatch_report.h"
#include "money.h"

namespace blocktime {

namespace {

constexpr const char* kMinus = "−";
constexpr const char* kNoWorking = "Settled before the dispatch report: no working kept.";
constexpr const char* kNotRebuilt = "The working couldn't be rebuilt for this flight.";

bool chargedByTheHour(std::string_view category) {
    return category == "pilots" || category == "flight_attendants" || category == "maintenance" ||
           category == "lease";
}

// "+$30", "−$60".
std::string signedDollars(Cents cents) {
    return std::string(cents < 0 ? kMinus : "+") + "$" + formatNumber(std::abs(cents) / 100);
}

// Each board id's amount: the categories, and "profit".
std::map<std::string, Cents> amounts(const Preview& p) {
    std::map<std::string, Cents> out;
    for (const auto* lines : {&p.income, &p.costs}) {
        for (const MoneyLine& m : *lines) out[m.category] += m.cents;
    }
    out["profit"] = p.totalCents;
    return out;
}

std::string minutesText(long long seconds) {
    const long long m = std::llround(std::abs(seconds) / 60.0);
    const char* way = seconds > 0 ? "longer" : "shorter";
    if (m == 0) return std::format("a little {} than planned", way);
    return std::format("{} minute{} {} than planned", m, m == 1 ? "" : "s", way);
}

std::vector<std::string> profitWorking(const Preview& p) {
    Cents income = 0, costs = 0;
    for (const MoneyLine& m : p.income) income += m.cents;
    for (const MoneyLine& m : p.costs) costs += m.cents;
    if (income == 0) return {"Costs " + formatMoneyFull(-costs) + ", with no fares"};
    return {"Fares " + formatMoneyFull(income), std::string(kMinus) + " costs " + formatMoneyFull(-costs)};
}

// The re-worked preview without its $0 lines (a fuel line with nothing to add is never posted).
Preview withoutZeroLines(Preview p) {
    std::erase_if(p.income, [](const MoneyLine& m) { return m.cents == 0; });
    std::erase_if(p.costs, [](const MoneyLine& m) { return m.cents == 0; });
    return p;
}

bool sameAmounts(const Preview& a, const FlightView& f) {
    const auto lines = [](const std::vector<MoneyLine>& v) {
        std::vector<std::pair<std::string, Cents>> out;
        for (const MoneyLine& m : v) out.emplace_back(m.category, m.cents);
        std::sort(out.begin(), out.end());
        return out;
    };
    return lines(a.income) == lines(f.income) && lines(a.costs) == lines(f.costs) && a.totalCents == f.totalCents;
}

}  // namespace

std::vector<SettledChange> changesAtSettling(const Preview& accepted, long long plannedBlockS, int plannedFuelAddedLb,
                                             const Preview& settled, long long blockS, int fuelAddedLb) {
    const auto was = amounts(accepted), now = amounts(settled);
    std::vector<std::string> ids;
    for (const BoardRow& r : boardRows(settled)) ids.push_back(r.id);
    for (const auto& [id, cents] : was) {
        if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.insert(ids.end() - 1, id);
    }
    std::vector<SettledChange> out;
    for (const std::string& id : ids) {
        const Cents w = was.contains(id) ? was.at(id) : 0, n = now.contains(id) ? now.at(id) : 0;
        if (w == n) continue;
        SettledChange c{id, n - w, "", ""};
        const bool cost = id != "profit" && (w < 0 || n < 0);
        c.tag = signedDollars(cost ? w - n : n - w);  // a cost's tag is what was paid more
        c.why = c.tag + " vs the dispatch report";
        if (id == "profit") {
            c.why += " (" + formatMoneyFull(w) + ")";
        } else if (id == "fuel" && fuelAddedLb != plannedFuelAddedLb) {
            const int d = fuelAddedLb - plannedFuelAddedLb;
            c.why += ": " + formatNumber(std::abs(d)) + " lb " + (d > 0 ? "more" : "less") + " fuel added than planned";
        } else if (chargedByTheHour(id) && plannedBlockS > 0 && blockS != plannedBlockS) {
            c.why += ": " + minutesText(blockS - plannedBlockS);
        }
        out.push_back(std::move(c));
    }
    return out;
}

SettledMoney settledMoney(db::Database& db, const FlightView& f) {
    SettledMoney out;
    out.money.income = f.income;
    out.money.costs = f.costs;
    out.money.totalCents = f.totalCents;
    out.money.fuelIncluded = true;

    db::Statement q(db, "SELECT f.flight_id, f.fuel_on_record_lb, f.fuel_out_lb, f.additional_fuel_lb,"
                        " f.fuel_price_cents_per_100lb, p.est_block_s, p.ramp_fuel_lb FROM flight f"
                        " LEFT JOIN flight_plan p USING (flight_id) WHERE f.log_flight_id = ?");
    q.bind(1, f.logFlightId);
    const bool found = q.next();
    const auto acceptance = found ? flightAcceptance(db, q.integer(0)) : std::nullopt;

    const auto fallback = [&](const char* text) {
        for (const auto* lines : {&out.money.income, &out.money.costs}) {
            for (const MoneyLine& m : *lines) out.lines[m.category] = {text};
        }
        out.lines["profit"] = profitWorking(out.money);
        return out;
    };
    if (!acceptance) return fallback(kNoWorking);

    const int onRecord = static_cast<int>(q.integer(1)), fuelOut = static_cast<int>(q.integer(2));
    const int extra = static_cast<int>(q.integer(3));
    const int fuelAdded = std::max(0, fuelOut - onRecord);
    const Preview reworked = withoutZeroLines(
        settleAccepted(acceptance->money, static_cast<double>(f.blockS) / 3600.0, fuelAdded, q.integer(4)));
    if (!sameAmounts(reworked, f)) return fallback(kNotRebuilt);

    out.money = reworked;
    out.workings = true;
    WorkingFacts facts;
    facts.rampFuelLb = fuelOut;  // the fuel at block out
    facts.fuelOnRecordLb = onRecord;
    facts.extraFuelLb = extra;
    facts.locked = true;
    for (const auto* lines : {&out.money.income, &out.money.costs}) {
        for (const MoneyLine& m : *lines) out.lines[m.category] = workingLines(m, facts);
    }
    out.lines["profit"] = profitWorking(out.money);
    const long long plannedBlockS = q.isNull(5) ? 0 : q.integer(5);
    const int plannedAdded = q.isNull(6) ? fuelAdded : std::max(0, static_cast<int>(q.integer(6)) - onRecord);
    out.changes = changesAtSettling(acceptance->money, plannedBlockS, plannedAdded, out.money, f.blockS, fuelAdded);
    return out;
}

}  // namespace blocktime
