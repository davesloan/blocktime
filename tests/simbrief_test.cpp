// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "geo.h"
#include "simbrief.h"

using namespace blocktime;

namespace {

std::string fixture(const char* name) {
    std::ifstream in(std::string(BLOCKTIME_SOURCE_DIR "/tests/data/") + name, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

DispatchRequest kbfiKsan() {
    DispatchRequest r;
    r.origin = "KBFI";
    r.destination = "KSAN";
    r.airlineIcao = "XLY";
    r.flightNumber = "101";
    r.airframeId = "730097_1790536204614";
    r.originRunway = "14R";
    r.destinationRunway = "27";
    r.passengers = 46;
    r.cargoLb = 0;
    return r;
}

SimbriefPlan plan() {
    std::string error;
    const auto p = parseOfp(fixture("ofp_v2_min.json"), &error);
    EXPECT_TRUE(p.has_value()) << error;
    return p.value_or(SimbriefPlan{});
}

PlanKey key(const std::string& plannedAt = "2026-11-23T14:00:00Z") {
    return {"KBFI", "KSAN", "730097_1790536204614", "737-800 Economy", plannedAt};
}

}  // namespace

TEST(SimBrief, DispatchUrl) {
    EXPECT_EQ(dispatchUrl(kbfiKsan()),
              "https://dispatch.simbrief.com/options/custom?orig=KBFI&dest=KSAN&airline=XLY&fltnum=101"
              "&type=730097_1790536204614&pax=46&cargo=0&units=LBS&origrwy=14R&destrwy=27");
}

TEST(SimBrief, DispatchUrlWithoutRunways) {
    DispatchRequest r = kbfiKsan();
    r.originRunway.clear();
    r.destinationRunway.clear();
    const std::string url = dispatchUrl(r);
    EXPECT_EQ(url.find("origrwy"), std::string::npos) << url;
    EXPECT_EQ(url.find("destrwy"), std::string::npos) << url;
    EXPECT_TRUE(url.ends_with("&units=LBS")) << url;
}

TEST(SimBrief, CargoInThousands) {  // checked by Dave: cargo=5 is 5,000 lb (docs/notes/simbrief-api.md)
    DispatchRequest r = kbfiKsan();
    r.cargoLb = 5200;
    EXPECT_NE(dispatchUrl(r).find("&cargo=5.2&"), std::string::npos) << dispatchUrl(r);
    r.cargoLb = 5234;
    EXPECT_NE(dispatchUrl(r).find("&cargo=5.234&"), std::string::npos) << dispatchUrl(r);
    r.cargoLb = 913;
    EXPECT_NE(dispatchUrl(r).find("&cargo=0.913&"), std::string::npos) << dispatchUrl(r);
}

TEST(SimBrief, DispatchUrlEncodesValues) {
    DispatchRequest r = kbfiKsan();
    r.airframeId = "a b&c";
    EXPECT_NE(dispatchUrl(r).find("&type=a%20b%26c&"), std::string::npos) << dispatchUrl(r);
}

TEST(SimBrief, OfpFetchUrl) {
    EXPECT_EQ(ofpFetchUrl("730097"),
              "https://www.simbrief.com/api/xml.fetcher.php?userid=730097&json=v2&client=BlockTime");
}

TEST(SimBrief, ParsesOfp) {
    const SimbriefPlan p = plan();
    EXPECT_EQ(p.requestId, "188511307");
    EXPECT_EQ(p.generatedAt, "2026-11-23T14:02:00Z");
    EXPECT_EQ(p.originIcao, "KBFI");
    EXPECT_EQ(p.destinationIcao, "KSAN");
    EXPECT_EQ(p.airframeId, "730097_1790536204614");
    EXPECT_EQ(p.units, "lbs");
    EXPECT_EQ(p.route, "BANGR9 BANGR DCT LKV DCT OAL J65 BLH DCT JLI SEAVU2");
    EXPECT_EQ(p.originRunway, "14R");
    EXPECT_EQ(p.destinationRunway, "27");
    EXPECT_EQ(p.cruiseAltitudeFt, 37000);
    EXPECT_EQ(p.estBlockS, 9060);
    EXPECT_EQ(p.rampFuelLb, 14200);
    EXPECT_EQ(p.enrouteBurnLb, 10900);
    EXPECT_EQ(p.estLandingWeightLb, 125400);
    EXPECT_EQ(p.originTransitionAltitudeFt, 18000);
    EXPECT_EQ(p.destinationTransitionLevelFt, 18000);
}

TEST(SimBrief, OfpErrorStatus) {
    std::string error;
    EXPECT_FALSE(parseOfp(R"({"fetch":{"userid":"","static_id":"","status":"Error: Unknown UserID","time":"0"}})",
                          &error)
                     .has_value());
    EXPECT_EQ(error, "Error: Unknown UserID");
}

TEST(SimBrief, OfpMissingFieldOrNotJson) {
    std::string error;
    std::string text = fixture("ofp_v2_min.json");
    text.replace(text.find("\"enroute_burn\""), 14, "\"other_burn\"");
    EXPECT_FALSE(parseOfp(text, &error).has_value());
    EXPECT_EQ(error, "SimBrief plan has no fuel.enroute_burn");
    EXPECT_FALSE(parseOfp("<html>Service unavailable</html>", &error).has_value());
    EXPECT_EQ(error, "SimBrief's answer wasn't a plan");
}

TEST(SimBrief, PlanMismatchUnits) {
    SimbriefPlan p = plan();
    p.units = "kgs";
    EXPECT_EQ(planMismatch(p, key()), "The SimBrief plan is in kilograms; BlockTime needs pounds.");
}

TEST(SimBrief, PlanMismatchAirports) {
    SimbriefPlan p = plan();
    p.destinationIcao = "KSEA";
    EXPECT_EQ(planMismatch(p, key()), "The latest SimBrief plan is KBFI–KSEA; this flight is KBFI–KSAN.");
}

TEST(SimBrief, PlanFromAnotherProfile) {
    SimbriefPlan p = plan();
    p.airframeId = "80_1722530034323";
    EXPECT_EQ(planMismatch(p, key()), "The latest SimBrief plan isn't for the 737-800 Economy's SimBrief profile.");
}

// D-305: the plan's registration is the shared profile's (the livery's default); BlockTime never reads or checks it.
TEST(SimBrief, PlanRegistrationIgnored) {
    const SimbriefPlan p = plan();  // the fixture's registration is nothing BlockTime knows
    EXPECT_EQ(planMismatch(p, key()), std::nullopt);
}

TEST(SimBrief, PlanMismatchStale) {  // generated 14:02Z; stale when before plannedAt minus 5 minutes
    const SimbriefPlan p = plan();
    EXPECT_FALSE(planMismatch(p, key("2026-11-23T14:00:00Z")).has_value());
    EXPECT_FALSE(planMismatch(p, key("2026-11-23T14:07:00Z")).has_value());
    EXPECT_EQ(planMismatch(p, key("2026-11-23T14:08:00Z")),
              "The latest SimBrief plan was generated at 14:02Z, before this flight was planned. Press Generate on "
              "SimBrief, then import again.");
}

TEST(SimBrief, PlanFits) { EXPECT_FALSE(planMismatch(plan(), key()).has_value()); }

TEST(SimBrief, RouteWithRunways) {  // what Navigraph Charts takes: KBFI/14R ..route.. KSAN/27
    SimbriefPlan p = plan();
    EXPECT_EQ(routeWithRunways(p), "KBFI/14R BANGR9 BANGR DCT LKV DCT OAL J65 BLH DCT JLI SEAVU2 KSAN/27");
    p.destinationRunway.clear();
    p.route = "DCT";
    EXPECT_EQ(routeWithRunways(p), "KBFI/14R DCT KSAN");
    p.route.clear();
    EXPECT_EQ(routeWithRunways(p), "KBFI/14R KSAN");
}

TEST(Simbrief, NavlogFromStoredPlan) {
    const std::vector<RoutePoint> route = parseNavlog(fixture("ofp-ksan-ksjc-navlog.json"));
    ASSERT_GT(route.size(), 3u);
    constexpr double kNm = 1852.0;
    EXPECT_LT(distanceMeters(route.front().lat, route.front().lon, 32.73, -117.19) / kNm, 30);
    EXPECT_LT(distanceMeters(route.back().lat, route.back().lon, 37.36, -121.93) / kNm, 30);
}

TEST(Simbrief, NavlogUnderFix) {
    const auto route = parseNavlog(R"({"navlog":{"fix":[{"pos_lat":"1.5","pos_long":"2.5"}]}})");
    ASSERT_EQ(route.size(), 1u);
    EXPECT_DOUBLE_EQ(route[0].lat, 1.5);
    EXPECT_DOUBLE_EQ(route[0].lon, 2.5);
}

TEST(Simbrief, NavlogMissingIsEmpty) {
    EXPECT_TRUE(parseNavlog("{}").empty());
    EXPECT_TRUE(parseNavlog("not json").empty());
    EXPECT_TRUE(parseNavlog(R"({"navlog":[{"pos_lat":"x","pos_long":"2"}]})").empty());
}

// The predictions' plan (D-192, D-212): each fix's elapsed time, fuel and speed, from Dave's stored KSAN → KSJC OFP.
TEST(Simbrief, PlanFixesFromNavlog) {
    const std::vector<PlanFix> fixes = parsePlanFixes(fixture("ofp-ksan-ksjc-navlog.json"));
    ASSERT_EQ(fixes.size(), 17u);
    EXPECT_EQ(fixes[5].ident, "TOC");
    EXPECT_EQ(fixes[5].elapsedS, 19 * 60 + 12);
    EXPECT_EQ(fixes[5].fuelLb, 9401);
    EXPECT_EQ(fixes[5].iasKt, 235);
    EXPECT_EQ(fixes[5].stage, "CLB");
    EXPECT_EQ(fixes[8].ident, "TOD");
    EXPECT_EQ(fixes[8].elapsedS, 39 * 60 + 38);
    EXPECT_EQ(fixes.back().ident, "KSJC");
    EXPECT_EQ(fixes.back().elapsedS, 3600 + 4 * 60 + 36);  // times.est_time_enroute
    EXPECT_EQ(fixes.back().fuelLb, 7040);
}

TEST(Simbrief, PlanFixesMatchNavlog) {
    const std::string ofp = fixture("ofp-ksan-ksjc-navlog.json");
    const std::vector<PlanFix> fixes = parsePlanFixes(ofp);
    const std::vector<RoutePoint> route = parseNavlog(ofp);
    ASSERT_EQ(fixes.size(), route.size());
    for (std::size_t i = 0; i < route.size(); ++i) {
        EXPECT_DOUBLE_EQ(fixes[i].at.lat, route[i].lat);
        EXPECT_DOUBLE_EQ(fixes[i].at.lon, route[i].lon);
    }
}

TEST(Simbrief, PlanFixesWithoutTimes) {
    const auto fixes = parsePlanFixes(
        R"({"navlog":[{"ident":"A","pos_lat":"1","pos_long":"2"},)"
        R"({"ident":"B","pos_lat":"1","pos_long":"3","time_total":"00:22:00","fuel_plan_onboard":"9000"},)"
        R"({"ident":"C","pos_lat":"1","pos_long":"4","time_total":"1320"}]})");
    ASSERT_EQ(fixes.size(), 3u);
    EXPECT_EQ(fixes[0].elapsedS, -1);
    EXPECT_EQ(fixes[0].fuelLb, -1);
    EXPECT_EQ(fixes[0].iasKt, 0);
    EXPECT_EQ(fixes[1].elapsedS, 1320);
    EXPECT_EQ(fixes[1].fuelLb, 9000);
    EXPECT_EQ(fixes[2].elapsedS, 1320);
}

TEST(Simbrief, DispatchUrlSendsExtraFuelInThousands) {
    DispatchRequest r = kbfiKsan();
    r.additionalFuelLb = 1500;
    EXPECT_NE(dispatchUrl(r).find("&addedfuel=1.5&addedfuel_units=wgt"), std::string::npos) << dispatchUrl(r);
    r.additionalFuelLb = 1234;
    EXPECT_NE(dispatchUrl(r).find("&addedfuel=1.234&"), std::string::npos) << dispatchUrl(r);
    r.additionalFuelLb = 0;
    EXPECT_EQ(dispatchUrl(r).find("addedfuel"), std::string::npos) << dispatchUrl(r);
}

TEST(Simbrief, ParsesLoadsAndExtraFuel) {
    std::string error;
    const auto p = parseOfp(fixture("ofp-ksan-ksjc-brief.json"), &error);
    ASSERT_TRUE(p.has_value()) << error;
    EXPECT_EQ(p->passengers, 44);
    EXPECT_EQ(p->freightLb, 0);
    EXPECT_EQ(p->cargoTotalLb, 2420);  // weights.cargo: 44 bags x 55 lb
    EXPECT_EQ(p->flightNumber, "8");
    EXPECT_EQ(p->extraFuelLb, 0);
    nlohmann::json ofp = nlohmann::json::parse(fixture("ofp-ksan-ksjc-brief.json"));
    ofp["weights"].erase("cargo");
    EXPECT_EQ(parseOfp(ofp.dump(), &error)->cargoTotalLb, -1);  // missing: no bag check
}

TEST(Simbrief, ParsesExtraFuelFromTheBucket) {
    nlohmann::json ofp = nlohmann::json::parse(fixture("ofp-ksan-ksjc-brief.json"));
    for (auto& b : ofp["fuel_extra"]["bucket"]) {
        if (b["label"] == "EXTRA") b["fuel"] = "1000";
    }
    std::string error;
    const auto p = parseOfp(ofp.dump(), &error);
    ASSERT_TRUE(p.has_value()) << error;
    EXPECT_EQ(p->extraFuelLb, 1000);
    // A plan without fuel_extra (ofp_v2_min) has none.
    EXPECT_EQ(plan().extraFuelLb, 0);
}

TEST(Simbrief, LoadCheck) {
    SimbriefPlan p = plan();
    p.passengers = 44;
    p.freightLb = 2300;
    p.flightNumber = "814";
    const ExpectedLoad flight{44, 2300, "814"};
    EXPECT_FALSE(loadMismatch(p, flight).has_value());
    p.freightLb = 2330;  // 1% is 23: 100 lb wins
    EXPECT_FALSE(loadMismatch(p, flight).has_value());
    p.freightLb = 2401;  // more cargo than the flight: refused
    EXPECT_EQ(loadMismatch(p, flight).value_or(""),
              "SimBrief has 44 passengers and 2,401 lb cargo; this flight has 44 and 2,300 lb. Open SimBrief to "
              "generate it again with this flight's loads.");
    p.freightLb = 1000;  // less: SimBrief offloaded it for its weight limits (D-297), not refused
    EXPECT_FALSE(loadMismatch(p, flight).has_value());
    p.freightLb = 20190;
    EXPECT_FALSE(loadMismatch(p, ExpectedLoad{44, 20000, "814"}).has_value());  // 1% = 200
    p.freightLb = 2300;
    p.passengers = 45;  // more passengers than the flight: refused
    EXPECT_EQ(loadMismatch(p, flight).value_or(""),
              "SimBrief has 45 passengers and 2,300 lb cargo; this flight has 44 and 2,300 lb. Open SimBrief to "
              "generate it again with this flight's loads.");
    p.passengers = 43;  // fewer: SimBrief's cut for its weight limits (D-321), not refused
    EXPECT_FALSE(loadMismatch(p, flight).has_value());
    p.passengers = 44;
    p.flightNumber = "815";
    EXPECT_EQ(loadMismatch(p, flight).value_or(""),
              "SimBrief has flight 815; this flight is 814. Open SimBrief to generate it again.");
}

// D-297: what SimBrief left behind, freight and bags, beyond the import check's tolerance.
TEST(Simbrief, CargoOffload) {
    SimbriefPlan p = plan();
    p.passengers = 44;
    p.flightNumber = "814";
    const ExpectedLoad flight{44, 15000, "814", 2420};  // 44 bags x 55 lb
    const auto offload = [&](int freight, int total) {
        p.freightLb = freight;
        p.cargoTotalLb = total;
        return cargoOffload(p, flight);
    };
    EXPECT_FALSE(offload(15000, 17420).any());
    EXPECT_FALSE(offload(14860, 17280).any());  // within 1% of 17,420 (174 lb): the flight keeps its figures
    EXPECT_EQ(offload(11800, 14220).cargoLb, 3200);  // freight only
    EXPECT_EQ(offload(11800, 14220).bagsLb, 0);
    EXPECT_EQ(offload(0, 2420).cargoLb, 15000);  // all the freight
    EXPECT_FALSE(offload(16000, 18420).any());   // more is loadMismatch's refusal, never an offload
    EXPECT_FALSE(offload(15000, -1).any());      // no weights.cargo: freight alone, unchanged
    EXPECT_EQ(offload(11800, -1).cargoLb, 3200);

    // Dave's CCR212, MLW-limited: 184 passengers' bags (10,120) and 45 lb freight planned; SimBrief carried no
    // freight and 8,419 lb in all, so the freight and 1,701 lb of bags stayed behind.
    const ExpectedLoad ccr{184, 45, "212", 10120};
    p.passengers = 184;
    p.freightLb = 0;
    p.cargoTotalLb = 8419;
    const Offload o = cargoOffload(p, ccr);
    EXPECT_EQ(o.cargoLb, 45);
    EXPECT_EQ(o.bagsLb, 1701);
}

TEST(Simbrief, OffloadNote) {
    EXPECT_EQ(offloadNote({3200, 0}, 12800),
              "SimBrief offloaded 3,200 lb of cargo for its weight limits; this flight now carries 12,800 lb.");
    EXPECT_EQ(offloadNote({0, 1701}, 45), "SimBrief left 1,701 lb of bags behind for its weight limits.");
    EXPECT_EQ(offloadNote({45, 1701}, 0),
              "SimBrief offloaded 45 lb of cargo and left 1,701 lb of bags behind for its weight limits; this flight "
              "now carries no cargo.");
}

// D-307, D-321: any flight takes SimBrief's passenger cut (fewer only).
TEST(Simbrief, AcceptsFewerPassengers) {
    SimbriefPlan p = plan();
    p.passengers = 148;
    p.freightLb = 5000;
    p.flightNumber = "1201";
    const ExpectedLoad flight{160, 5000, "1201", 8800};
    EXPECT_FALSE(loadMismatch(p, flight).has_value());
    p.passengers = 170;
    EXPECT_TRUE(loadMismatch(p, flight).has_value()) << "more passengers are still refused";
    p.passengers = 148;
    p.flightNumber = "1205";
    EXPECT_TRUE(loadMismatch(p, flight).has_value()) << "so is another flight number";
}

TEST(Simbrief, TrimPassengersEconomyFirst) {  // D-309
    const std::vector<CabinLoad> cabins{{"first", 12}, {"economy", 148}};
    const auto trimmed = trimPassengers(cabins, 150);
    ASSERT_EQ(trimmed.size(), 2u);
    EXPECT_EQ(trimmed[0].cabinClass, "first");
    EXPECT_EQ(trimmed[0].passengers, 12);
    EXPECT_EQ(trimmed[1].passengers, 138);
    const auto few = trimPassengers(cabins, 5);
    EXPECT_EQ(few[0].passengers, 5);
    EXPECT_EQ(few[1].passengers, 0);
    const auto three = trimPassengers({{"first", 12}, {"business", 42}, {"economy", 316}}, 40);
    EXPECT_EQ(three[0].passengers, 12);
    EXPECT_EQ(three[1].passengers, 28);
    EXPECT_EQ(three[2].passengers, 0);
}

TEST(Simbrief, OffloadNoteWithPassengers) {
    Offload o;
    o.passengers = 12;
    o.cargoLb = 1200;
    EXPECT_EQ(offloadNote(o, 5800, 148),
              "SimBrief offloaded 12 passengers and 1,200 lb of cargo for its weight limits; this flight now carries "
              "148 passengers and 5,800 lb.");
    o.cargoLb = 0;
    EXPECT_EQ(offloadNote(o, 7000, 148),
              "SimBrief offloaded 12 passengers for its weight limits; this flight now carries 148 passengers.");
    EXPECT_TRUE(o.any());
}
