// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The money's balance (docs/money.md "The targets"): reference legs priced with the shipped rates.yaml and aircraft
// files, so a later edit that breaks the balance fails here. The legs and fuel are the brainstorm's model. If one
// fails, the shipped values disagree with docs/money.md: look at the values, don't widen a band.

#include <cmath>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "catalog.h"
#include "pricing.h"
#include "rates.h"

using namespace blocktime;

namespace {

const Rates& shippedRates() {
    static const Rates rates = [] {
        std::string error;
        const auto r = loadRates(BLOCKTIME_SOURCE_DIR "/config/rates.yaml", &error);
        EXPECT_TRUE(r.has_value()) << error;
        return r.value_or(Rates{});
    }();
    return rates;
}

const Catalog& shippedCatalog() {
    static const Catalog catalog = [] {
        std::vector<std::string> notices;
        return loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", &notices);
    }();
    return catalog;
}

struct Leg {
    double net = 0;         // dollars
    double blockHours = 0;  // the estimate: no plan
};

// One daytime leg with no belly cargo: 95% of each cabin (floored), fuel added fixed + perNm x distance with nothing on
// record, block time from the distance and cruise speed.
Leg leg(const char* typeCode, FlightKind kind, const std::vector<Cabin>& cabins, int mlwLb, double distanceNm,
        int fixedFuelLb, double fuelLbPerNm) {
    const CatalogType* type = shippedCatalog().type(typeCode);
    EXPECT_NE(type, nullptr) << typeCode;
    if (!type) return {};
    PriceInput in;
    in.kind = kind;
    in.family = type->family;
    in.role = type->role;
    for (const Cabin& c : cabins) {
        in.seatsInstalled += c.seats;
        in.cabins.push_back({c.cabinClass, static_cast<int>(std::floor(c.seats * 0.95))});
    }
    in.distanceNm = distanceNm;
    in.cruiseSpeedKt = type->cruiseSpeedKt;
    in.mlwLb = mlwLb;
    in.fuelPriceCentsPer100Lb = shippedRates().fuelPer100Lb;
    in.fuelAddedLb = static_cast<int>(std::lround(fixedFuelLb + fuelLbPerNm * distanceNm));
    in.leaseCentsPerHour = type->hourlyLeaseCents;
    return {static_cast<double>(pricePreview(in, shippedRates()).totalCents) / 100.0, blockHoursFor(in)};
}

Leg b738(double nm) { return leg("737-800", FlightKind::Passenger, {{"economy", 184}}, 146300, nm, 2500, 12); }
Leg bbj(double nm) { return leg("737-800 BBJ2", FlightKind::Vip, {{"economy", 48}}, 144000, nm, 2500, 12); }
Leg b77w(double nm) {
    return leg("777-300ER", FlightKind::Passenger, {{"first", 12}, {"business", 42}, {"economy", 316}}, 554000, nm,
               7000, 38);
}

// D-216: profit per hour of Dave's time, the block time plus an hour at the gates.
double perHour(const Leg& l) { return l.net / (l.blockHours + 1); }

}  // namespace

TEST(MoneyBalance, Reference737Leg) {
    const double net = b738(562).net;  // the model: about $14,900
    EXPECT_GE(net, 10000);
    EXPECT_LE(net, 17000);
}

TEST(MoneyBalance, Reference777AboutTwice) {
    const double ratio = b77w(612).net / b738(562).net;  // the model: 2.1x
    EXPECT_GE(ratio, 1.7);
    EXPECT_LE(ratio, 2.5);
}

TEST(MoneyBalance, BbjAbove737Below777) {
    const double net = bbj(562).net;
    EXPECT_GT(net, b738(562).net);
    EXPECT_LT(net, b77w(612).net);
}

TEST(MoneyBalance, ShortLegsPayBestPerHour) {
    for (Leg (*type)(double) : {&b738, &bbj, &b77w}) {
        EXPECT_GT(perHour(type(300)), perHour(type(1000)));
        EXPECT_GT(perHour(type(1000)), perHour(type(2800)));
    }
}
