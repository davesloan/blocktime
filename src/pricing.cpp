// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "pricing.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace blocktime {

namespace {

constexpr double kTaxiAndClimbHours = 0.5;

// How a line is worked out: the quantities, the rate and what it's per.
struct Working {
    std::vector<Quantity> quantities;
    double rateDollars = 0;
    int rateBasis = 1;
    const char* rateUnit = "";
};

Working per(std::vector<Quantity> quantities, double rateDollars, int rateBasis = 1, const char* rateUnit = "") {
    return {std::move(quantities), rateDollars, rateBasis, rateUnit};
}

// One line, worked out from its working so the two can't disagree: exact cents, then rounded to $5 (D-080). A cost
// is negative. Lines worth nothing are left out, unless `keepZero` (the fuel line once the fuel is known, D-223).
Cents centsOf(const std::vector<Quantity>& quantities, double rateDollars, int rateBasis) {
    double dollars = rateDollars;
    for (const Quantity& q : quantities) dollars *= q.value;
    dollars /= rateBasis;
    return roundToFiveDollars(static_cast<Cents>(std::llround(dollars * 100)));
}

void add(std::vector<MoneyLine>& lines, const char* category, const char* label, Working w, bool isCost = false,
         bool keepZero = false) {
    const Cents cents = centsOf(w.quantities, w.rateDollars, w.rateBasis);
    if (cents == 0 && !keepZero) return;
    lines.push_back(
        {category, label, isCost ? -cents : cents, std::move(w.quantities), w.rateDollars, w.rateBasis, w.rateUnit});
}

void cost(std::vector<MoneyLine>& lines, const char* category, const char* label, Working w, bool keepZero = false) {
    add(lines, category, label, std::move(w), true, keepZero);
}

// A fare to the nearest $5, halves up, like a money line (D-080, D-257).
double fareToFiveDollars(double dollars) {
    return static_cast<double>(roundToFiveDollars(static_cast<Cents>(std::llround(dollars * 100)))) / 100;
}

Quantity passengers(int n) { return {static_cast<double>(n), "passengers"}; }
Quantity pounds(int lb, const char* unit = "lb") { return {static_cast<double>(lb), unit}; }

// One decimal, dropped when it's 0: "2.5", "1,043.3", "900". Hours get two when the hundredths aren't 0: "2.96".
std::string quantityText(double value, std::string_view unit) {
    if (unit == "h") {
        const long long hundredths = std::llround(value * 100);
        if (hundredths % 10 != 0) {
            const long long frac = std::abs(hundredths % 100);
            return formatNumber(hundredths / 100) + "." + (frac < 10 ? "0" : "") + std::to_string(frac);
        }
    }
    const long long tenths = std::llround(value * 10);
    if (tenths % 10 == 0) return formatNumber(tenths / 10);
    return formatNumber(tenths / 10) + "." + std::to_string(std::abs(tenths % 10));
}

// Whole dollars bare, else two decimals, more (up to 4) only when needed: "$250", "$157.50", "$0.4125".
std::string rateText(double dollars) {
    const long long tenThousandths = std::llround(dollars * 10000);
    const std::string whole = "$" + formatNumber(tenThousandths / 10000);
    const long long fraction = tenThousandths % 10000;
    if (fraction == 0) return whole;
    std::string digits = std::to_string(10000 + fraction).substr(1);  // always four digits
    while (digits.size() > 2 && digits.back() == '0') digits.pop_back();
    return whole + "." + digits;
}

int passengersIn(const std::vector<CabinLoad>& cabins, const char* cabinClass) {
    for (const CabinLoad& c : cabins) {
        if (c.cabinClass == cabinClass) return c.passengers;
    }
    return 0;
}

}  // namespace

std::string workingText(const MoneyLine& line) {
    if (line.rateDollars == 0) return "";
    std::string out;
    for (const Quantity& q : line.quantities) out += quantityText(q.value, q.unit) + " " + q.unit + " × ";
    return out + rateWorkingText(line);
}

std::string rateWorkingText(const MoneyLine& line) {
    if (line.rateDollars == 0) return "";
    std::string out = rateText(line.rateDollars);
    if (!line.rateUnit.empty()) {
        out += " / ";
        if (line.rateBasis > 1) out += formatNumber(line.rateBasis) + " ";
        out += line.rateUnit;
    }
    return out;
}

int pilotsFor(double blockHours) { return blockHours > 12 ? 4 : blockHours > 8 ? 3 : 2; }

int flightAttendantsFor(int seatsInstalled) { return seatsInstalled < 20 ? 0 : (seatsInstalled + 49) / 50; }

double estimatedBlockHours(double distanceNm, int cruiseSpeedKt) {
    return distanceNm / cruiseSpeedKt + kTaxiAndClimbHours;
}

double blockHoursFor(const PriceInput& in) {
    return in.planBlockS ? *in.planBlockS / 3600.0 : estimatedBlockHours(in.distanceNm, in.cruiseSpeedKt);
}

Preview pricePreview(const PriceInput& in, const Rates& r) {
    Preview p;
    const FamilyRates& f = in.family == "777" ? r.widebody : r.narrowbody;
    const bool vip = in.role == "executive";
    const double h = blockHoursFor(in);
    const double crewH = in.actualBlockHours.value_or(h);  // D-109
    int people = 0;
    for (const CabinLoad& c : in.cabins) people += c.passengers;

    if (in.kind == FlightKind::Delivery) {  // D-287: no costs, only the bonus
        add(p.income, "self_delivery_bonus", "Self-Delivery Bonus", per({}, r.selfDeliveryBonus, 1, "delivery"));
        p.fuelIncluded = true;
        for (const MoneyLine& m : p.income) p.totalCents += m.cents;
        return p;
    }

    // Income. Each passenger's fare is rounded to $5, so a fare line is a whole multiple of $5 and its working reads
    // "140 passengers × $160" (D-257). Business and first are worked from the exact economy fare, then rounded.
    const double economyFare = r.economyBase + r.economyPerNm * in.distanceNm;
    if (in.kind == FlightKind::Passenger) {
        add(p.income, "economy_fares", "Economy fares",
            per({passengers(passengersIn(in.cabins, "economy"))}, fareToFiveDollars(economyFare)));
        add(p.income, "business_fares", "Business fares",
            per({passengers(passengersIn(in.cabins, "business"))},
                fareToFiveDollars(r.businessTimesEconomy * economyFare)));
        add(p.income, "first_fares", "First fares",
            per({passengers(passengersIn(in.cabins, "first"))}, fareToFiveDollars(r.firstTimesEconomy * economyFare)));
    } else if (in.kind == FlightKind::Vip) {
        add(p.income, "vip_fares", "VIP fares",
            per({passengers(people)}, fareToFiveDollars(r.vipFareBase + r.vipFarePerNm * in.distanceNm)));
    } else if (in.kind == FlightKind::Charter) {
        add(p.income, "charter", "Charter", per({{std::max(h, r.charterMinHours), "h"}}, r.charterPerHour));
    }
    if (in.cargoLb > 0) {  // freighters at their family's rate, belly cargo at the airline rate (D-285)
        const bool freighter = in.role == "freighter";
        const double base = freighter ? f.freighterCargoBasePer100Lb : r.cargoBasePer100Lb;
        const double perNm = freighter ? f.freighterCargoPer100LbPerNm : r.cargoPer100LbPerNm;
        add(p.income, "cargo", "Cargo", per({pounds(in.cargoLb)}, base + perNm * in.distanceNm, 100, "lb"));
    }

    // Costs.
    std::optional<int> fuelLb = in.fuelAddedLb;
    if (!fuelLb && in.planRampFuelLb) fuelLb = std::max(0, *in.planRampFuelLb - in.fuelOnRecordLb);  // D-223
    if (fuelLb) {
        cost(p.costs, "fuel", "Fuel",
             per({pounds(*fuelLb)}, static_cast<double>(in.fuelPriceCentsPer100Lb) / 100.0, 100, "lb"), true);
        p.fuelIncluded = true;
    }
    cost(p.costs, "landing_fee", "Landing fee", per({pounds(in.mlwLb, "lb MLW")}, r.landingPer1000LbMlw, 1000, "lb"));
    if (in.kind != FlightKind::Charter) {
        cost(p.costs, "gate", "Departure / gate", per({}, f.gate, 1, "departure"));
        cost(p.costs, "handling", "Ground crew", per({}, f.handling, 1, "departure"));
    }
    if (in.kind == FlightKind::Charter) {
        cost(p.costs, "ga_services", "GA services", per({}, r.gaServices, 1, "departure"));
    }
    cost(p.costs, "atc", "ATC / navigation", per({{in.distanceNm, "nm"}}, f.atcPerNm));
    const double perPassenger = r.catering[h < 3 ? 0 : h < 8 ? 1 : 2] * (vip ? r.vipCateringTimes : 1);
    cost(p.costs, "catering", "Catering", per({passengers(people)}, perPassenger));
    cost(p.costs, "cargo_handling", "Cargo handling", per({pounds(in.cargoLb)}, r.cargoHandlingPer1000Lb, 1000, "lb"));
    const Quantity crewHours{crewH, "h"};
    cost(p.costs, "pilots", "Pilots",
         per({crewHours, {static_cast<double>(pilotsFor(crewH)), "pilots"}}, vip ? r.vipPilotPerHour : f.pilotPerHour));
    if (in.role != "freighter") {
        const double attendants = flightAttendantsFor(in.seatsInstalled) * (vip ? r.vipFlightAttendantsTimes : 1);
        cost(p.costs, "flight_attendants", "Flight attendants",
             per({crewHours, {attendants, "attendants"}},
                 vip ? r.vipFlightAttendantPerHour : r.flightAttendantPerHour));
    }
    cost(p.costs, "maintenance", "Maintenance", per({crewHours}, f.maintenancePerHour));
    cost(p.costs, "lease", "Lease", per({crewHours}, static_cast<double>(in.leaseCentsPerHour) / 100.0));  // D-284

    for (const MoneyLine& m : p.income) p.totalCents += m.cents;
    for (const MoneyLine& m : p.costs) p.totalCents += m.cents;
    return p;
}

Preview settleAccepted(const Preview& accepted, double actualBlockHours, int fuelAddedLb,
                       Cents /*fuelPriceCentsPer100Lb: unused since D-294, see pricing.h*/) {
    Preview p = accepted;
    for (MoneyLine& m : p.costs) {
        if (m.category == "pilots") {
            m.quantities = {{actualBlockHours, "h"}, {static_cast<double>(pilotsFor(actualBlockHours)), "pilots"}};
        } else if (m.category == "flight_attendants" || m.category == "maintenance" || m.category == "lease") {
            if (m.quantities.empty()) continue;
            m.quantities[0].value = actualBlockHours;
        } else if (m.category == "fuel") {
            m.quantities = {pounds(fuelAddedLb)};
        } else {
            continue;
        }
        m.cents = -centsOf(m.quantities, m.rateDollars, m.rateBasis);
    }
    p.fuelIncluded = true;
    p.totalCents = 0;
    for (const MoneyLine& m : p.income) p.totalCents += m.cents;
    for (const MoneyLine& m : p.costs) p.totalCents += m.cents;
    return p;
}

MoneyLine costLine(std::string category, std::string label, std::vector<Quantity> quantities, double rateDollars) {
    double dollars = rateDollars;
    for (const Quantity& q : quantities) dollars *= q.value;
    const Cents cents = roundToFiveDollars(static_cast<Cents>(std::llround(dollars * 100)));
    return {std::move(category), std::move(label), -cents, std::move(quantities), rateDollars, 1, ""};
}

int crewFor(std::string_view role, bool delivery, int seatsInstalled, double blockHours, int vipAttendantsTimes) {
    int crew = pilotsFor(blockHours);
    if (!delivery && role != "freighter") {
        crew += flightAttendantsFor(seatsInstalled) * (role == "executive" ? vipAttendantsTimes : 1);
    }
    return crew;
}

}  // namespace blocktime
