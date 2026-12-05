// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// rotations.yaml and the admin fees (D-292, D-333, D-338). The reference legs are money_balance_test's: priced with
// the shipped rates.yaml and aircraft files, so an edit that breaks D-292's nets fails here. If one fails, tune the
// admin rates in config/rotations.yaml, don't widen a band.

#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "catalog.h"
#include "pricing.h"
#include "rates.h"
#include "rotation_config.h"

using namespace blocktime;

namespace {

const std::filesystem::path kShipped = BLOCKTIME_SOURCE_DIR "/config/rotations.yaml";

const RotationConfig& shippedConfig() {
    static const RotationConfig config = [] {
        std::string error;
        const auto c = readRotationConfig(kShipped, &error);
        EXPECT_TRUE(c.has_value()) << error;
        return c.value_or(RotationConfig{});
    }();
    return config;
}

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
    static const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    return catalog;
}

// A leg of 85% loads (floored: the average of the rolled day and night bands, as blocktime-rotations showed them on
// a real rotation; 95% left real legs about $2,000 short), no belly cargo, fuel added fixed + perNm x distance, block
// time from the distance and cruise speed; then its admin fees at `hours`. The net in dollars.
double net(const char* typeCode, FlightKind kind, const std::vector<Cabin>& cabins, int mlwLb, double nm,
           int fixedFuelLb, double fuelLbPerNm, double hours) {
    const CatalogType* type = shippedCatalog().type(typeCode);
    EXPECT_NE(type, nullptr) << typeCode;
    if (!type) return 0;
    PriceInput in;
    in.kind = kind;
    in.family = type->family;
    in.role = type->role;
    for (const Cabin& c : cabins) {
        in.seatsInstalled += c.seats;
        in.cabins.push_back({c.cabinClass, static_cast<int>(std::floor(c.seats * 0.85))});
    }
    in.distanceNm = nm;
    in.cruiseSpeedKt = type->cruiseSpeedKt;
    in.mlwLb = mlwLb;
    in.fuelPriceCentsPer100Lb = shippedRates().fuelPer100Lb;
    in.fuelAddedLb = static_cast<int>(std::lround(fixedFuelLb + fuelLbPerNm * nm));
    in.leaseCentsPerHour = type->hourlyLeaseCents;
    const Preview p = pricePreview(in, shippedRates());
    const MoneyLine admin = adminFeeLine(shippedConfig(), type->family, blockHoursFor(in), nm, hours);
    return static_cast<double>(p.totalCents + admin.cents) / 100.0;
}

double b738(double hours) {
    return net("737-800", FlightKind::Passenger, {{"economy", 184}}, 146300, 562, 2500, 12, hours);
}
double b77w(double hours) {
    return net("777-300ER", FlightKind::Passenger, {{"first", 12}, {"business", 42}, {"economy", 316}}, 554000, 612,
               7000, 38, hours);
}
double bbj(double hours) {
    return net("737-800 BBJ2", FlightKind::Vip, {{"economy", 48}}, 144000, 562, 2500, 12, hours);
}

}  // namespace

TEST(RotationConfig, ShippedFileReads) {
    const RotationConfig& c = shippedConfig();
    EXPECT_EQ(c.dispatchHour, 5);
    EXPECT_EQ(c.dispatchMinute, 30);
    EXPECT_EQ(c.curfewHour, 23);
    EXPECT_EQ(c.slackMin, 20);
    EXPECT_EQ(c.spacingMin, 30);
    EXPECT_EQ(c.onTimeMin, 15);
    EXPECT_DOUBLE_EQ(c.rampHours, 500);
    EXPECT_DOUBLE_EQ(c.taxiOutLongChance, 0.1);
    EXPECT_GT(c.narrowbody.perBlockHour, 0);
    EXPECT_GT(c.widebody.perNm, 0);
}

TEST(RotationConfig, MissingKeyNamed) {
    std::ifstream in(kShipped);
    std::stringstream text;
    text << in.rdbuf();
    std::string body = text.str();
    const auto at = body.find("slack_min:");
    ASSERT_NE(at, std::string::npos);
    body.erase(at, body.find('\n', at) - at);
    const auto file = std::filesystem::temp_directory_path() / "blocktime-rotations-test.yaml";
    std::ofstream(file) << body;
    std::string error;
    EXPECT_FALSE(readRotationConfig(file, &error).has_value());
    EXPECT_NE(error.find("slack_min"), std::string::npos) << error;
    std::filesystem::remove(file);
}

TEST(AdminFees, ReferenceLegNets) {
    for (double (*leg)(double) : {&b738, &b77w}) {
        RecordProperty(leg == &b738 ? "b738" : "b77w", std::to_string(leg(0)) + " / " + std::to_string(leg(500)));
        EXPECT_GE(leg(0), 250);
        EXPECT_LE(leg(0), 500);
        EXPECT_GE(leg(500), 1000);
        EXPECT_LE(leg(500), 1400);
        EXPECT_DOUBLE_EQ(leg(800), leg(500)) << "the ramp stops at 500 h";
        EXPECT_LT(leg(0), leg(250));
    }
    const double vip = bbj(0);
    RecordProperty("bbj2_net_at_0h", std::to_string(vip));
    EXPECT_GE(vip, 250) << "add an executive admin rate";
    EXPECT_LE(vip, 1500) << "add an executive admin rate";
}

TEST(AdminFees, LineShape) {
    const MoneyLine line = adminFeeLine(shippedConfig(), "737", 1.75, 562, 0);
    EXPECT_EQ(line.category, "admin_fees");
    EXPECT_EQ(line.label, "Admin fees");
    EXPECT_LT(line.cents, 0);
    EXPECT_EQ(line.cents % 500, 0);
    ASSERT_EQ(line.quantities.size(), 1u);  // the distance part is folded into the hourly rate
    EXPECT_EQ(line.quantities[0].unit, "h");
    EXPECT_DOUBLE_EQ(line.quantities[0].value, 1.75);
    EXPECT_FALSE(workingText(line).empty());
}

// --demo flies with the built-in numbers when its scratch copy has no rotations.yaml: they must be the shipped ones.
TEST(RotationConfig, DefaultsMatchShippedFile) { EXPECT_TRUE(shippedConfig() == RotationConfig{}); }
