// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "dispatch_report.h"
#include "planned_flight.h"
#include "pricing.h"
#include "rates.h"
#include "settled_money.h"

using namespace blocktime;

namespace {

// 900 nm, BBJ2, a plan of 2:30 block and 9,200 lb ramp fuel with 3,300 lb on board.
PriceInput vip() {
    PriceInput in;
    in.kind = FlightKind::Vip;
    in.family = "737";
    in.role = "executive";
    in.seatsInstalled = 48;
    in.cabins = {{"economy", 46}};
    in.distanceNm = 900;
    in.cruiseSpeedKt = 450;
    in.mlwLb = 146300;
    in.fuelPriceCentsPer100Lb = 4100;
    in.planBlockS = 9000;
    in.planRampFuelLb = 9200;
    in.fuelOnRecordLb = 3300;
    return in;
}

PriceInput passengers() {
    PriceInput in = vip();
    in.kind = FlightKind::Passenger;
    in.role = "airliner";
    in.seatsInstalled = 160;
    in.cabins = {{"business", 16}, {"economy", 124}};
    in.cargoLb = 2000;
    in.planBlockS = 6240;  // 1:44
    return in;
}

const MoneyLine* find(const Preview& p, const std::string& category) {
    for (const auto* lines : {&p.income, &p.costs}) {
        for (const MoneyLine& m : *lines) {
            if (m.category == category) return &m;
        }
    }
    return nullptr;
}

double sweeps(const Ring& r) {
    double sum = 0;
    for (const RingSlice& s : r.slices) sum += s.sweep;
    return sum;
}

}  // namespace

TEST(SettleAccepted, OnlyCrewMaintenanceAndFuelMove) {
    const Preview accepted = pricePreview(passengers(), Rates{});
    const Preview settled = settleAccepted(accepted, 2.1, 6400, 4100);
    for (const char* fixed : {"economy_fares", "business_fares", "cargo", "landing_fee", "gate", "handling", "atc",
                              "catering", "cargo_handling"}) {
        ASSERT_NE(find(accepted, fixed), nullptr) << fixed;
        ASSERT_NE(find(settled, fixed), nullptr) << fixed;
        EXPECT_EQ(find(settled, fixed)->cents, find(accepted, fixed)->cents) << fixed;
    }
    const MoneyLine& pilots = *find(settled, "pilots");
    EXPECT_EQ(pilots.cents, -roundToFiveDollars(std::llround(2.1 * 2 * find(accepted, "pilots")->rateDollars * 100)));
    EXPECT_DOUBLE_EQ(pilots.quantities.at(0).value, 2.1);
    EXPECT_EQ(find(settled, "fuel")->cents, -roundToFiveDollars(std::llround(6400 * 41.0 / 100 * 100)));
    Cents total = 0;
    for (const auto* lines : {&settled.income, &settled.costs}) {
        for (const MoneyLine& m : *lines) total += m.cents;
    }
    EXPECT_EQ(settled.totalCents, total);
}

TEST(SettleAccepted, ThirdPilotOverEightHours) {
    PriceInput in = passengers();
    in.planBlockS = static_cast<int>(7.9 * 3600);
    const Preview settled = settleAccepted(pricePreview(in, Rates{}), 8.2, 6400, 4100);
    EXPECT_DOUBLE_EQ(find(settled, "pilots")->quantities.at(1).value, 3);
}

// D-294: a missing fuel line stays missing (only a free delivery lacks one, and it must stay free).
TEST(SettleAccepted, NoMissingFuelLineAdded) {
    Preview accepted = pricePreview(passengers(), Rates{});
    std::erase_if(accepted.costs, [](const MoneyLine& m) { return m.category == "fuel"; });
    const Preview settled = settleAccepted(accepted, 1.8, 800, 4100);
    EXPECT_EQ(find(settled, "fuel"), nullptr);
}

TEST(Working, HoursTwoDecimals) {
    MoneyLine pilots{"pilots", "Pilots", -148000, {{2.96, "h"}, {2, "pilots"}}, 250, 1, ""};
    EXPECT_EQ(workingText(pilots), "2.96 h × 2 pilots × $250");
    pilots.quantities[0].value = 2.5;
    EXPECT_EQ(workingText(pilots), "2.5 h × 2 pilots × $250");
}

TEST(Pricing, ZeroFuelToAddKeepsTheFuelLine) {
    PriceInput in = vip();
    in.planRampFuelLb = 3000;  // less than the 3,300 on board
    const Preview p = pricePreview(in, Rates{});
    ASSERT_NE(find(p, "fuel"), nullptr);
    EXPECT_EQ(find(p, "fuel")->cents, 0);
    EXPECT_TRUE(p.fuelIncluded);
}

TEST(Board, RowsAndText) {
    const std::vector<BoardRow> rows = boardRows(pricePreview(vip(), Rates{}));
    ASSERT_GE(rows.size(), 3u);
    EXPECT_EQ(rows.front().id, "vip_fares");
    EXPECT_EQ(rows.front().label, "VIP fares");
    EXPECT_EQ(rows.front().tone, BoardRow::Tone::Income);
    EXPECT_EQ(rows.front().value.front(), '+');
    EXPECT_EQ(rows.back().id, "profit");
    EXPECT_EQ(rows.back().label, "Profit");
    EXPECT_EQ(rows.back().tone, BoardRow::Tone::Profit);
    EXPECT_EQ(boardText({"fuel", "Fuel", "-$2,420", BoardRow::Tone::Cost}), "FUEL         -$2,420");
    EXPECT_EQ(boardText({"x", "Flight attendants", "-$12,345", BoardRow::Tone::Cost}), "FLIGHT ATTE -$12,345");
    EXPECT_EQ(boardText({"x", "Flight attendants", "-$12,345", BoardRow::Tone::Cost}).size(), 20u);
    EXPECT_EQ(boardLabel("flight_attendants", "Flight attendants"), "Cabin crew");
    EXPECT_EQ(boardLabel("cargo_handling", "Cargo handling"), "Cargo hdlg");
    EXPECT_EQ(boardLabel("atc", "ATC / navigation"), "ATC fees");
    EXPECT_EQ(boardLabel("landing_fee", "Landing fee"), "Landing");
    EXPECT_EQ(boardLabel("gate", "Departure / gate"), "Gate");
    EXPECT_EQ(boardLabel("handling", "Ground crew"), "Grd crew");
    EXPECT_EQ(boardLabel("pilots", "Pilots"), "Pilots");
    EXPECT_EQ(boardValue(-124000, BoardRow::Tone::Loss), "-$1,240");
    EXPECT_EQ(boardValue(876000, BoardRow::Tone::Profit), "$8,760");
}

// A flight with nobody aboard has no fares and a loss.
TEST(Board, EmptyFlightHasNoFaresAndALoss) {
    PriceInput in = vip();
    in.cabins = {};
    const std::vector<BoardRow> rows = boardRows(pricePreview(in, Rates{}));
    for (const BoardRow& r : rows) EXPECT_NE(r.tone, BoardRow::Tone::Income) << r.id;
    EXPECT_EQ(rows.back().id, "profit");
    EXPECT_EQ(rows.back().tone, BoardRow::Tone::Loss);
    EXPECT_EQ(rows.back().value.front(), '-');
}

TEST(Ring, ProfitCircleIsTheFares) {
    const Preview p = pricePreview(vip(), Rates{});
    ASSERT_GT(p.totalCents, 0);
    const Ring r = ring(p);
    EXPECT_FALSE(r.loss);
    EXPECT_NEAR(sweeps(r), 1.0, 1e-9);
    EXPECT_EQ(r.slices.front().id, "fuel");
    EXPECT_EQ(r.slices.front().family, "fuel");
    EXPECT_EQ(r.slices.back().id, "profit");
    EXPECT_EQ(r.slices.back().family, "profit");
    EXPECT_NEAR(r.slices.back().sweep, static_cast<double>(p.totalCents) / p.income.at(0).cents, 1e-9);
    EXPECT_EQ(ringFamily("landing_fee"), "airport");
    EXPECT_EQ(ringFamily("pilots"), "crew");
    EXPECT_EQ(ringFamily("catering"), "service");
}

TEST(Ring, LossCircleIsTheCosts) {
    PriceInput in = vip();
    in.cabins = {};  // nobody aboard
    const Ring r = ring(pricePreview(in, Rates{}));
    EXPECT_TRUE(r.loss);
    for (const RingSlice& s : r.slices) EXPECT_NE(s.id, "profit");
    EXPECT_NEAR(sweeps(r), 1.0, 1e-9);
}

TEST(Ring, ZeroLineHasNoSlice) {
    PriceInput in = vip();
    in.planRampFuelLb = 3000;
    const Ring r = ring(pricePreview(in, Rates{}));
    double next = 0;
    for (const RingSlice& s : r.slices) {
        EXPECT_NE(s.id, "fuel");
        EXPECT_NEAR(s.start, next, 1e-12) << s.id;
        next = s.start + s.sweep;
    }
    EXPECT_NEAR(next, 1.0, 1e-9);
}

TEST(Working, FuelDerivation) {
    const Preview p = pricePreview(vip(), Rates{});
    const MoneyLine& fuel = *find(p, "fuel");
    EXPECT_EQ(workingLines(fuel, {9200, 3300, 0, false}),
              (std::vector<std::string>{"9,200 lb block fuel", "− 3,300 lb on board",
                                        "= 5,900 lb added × $41 / 100 lb", "Price locked when you dispatched"}));
    EXPECT_EQ(workingLines(fuel, {3000, 3300, 0, false}).at(2), "= 0 lb added × $41 / 100 lb");
    const MoneyLine& pilots = *find(p, "pilots");
    EXPECT_EQ(workingLines(pilots, {9200, 3300, 0, false}),
              (std::vector<std::string>{workingText(pilots), "Charged on the actual block time"}));
    EXPECT_EQ(workingLines(pilots, {9200, 3300, 0, true}), (std::vector<std::string>{workingText(pilots)}));
    const MoneyLine& fares = p.income.at(0);
    EXPECT_EQ(workingLines(fares, {9200, 3300, 0, false}), (std::vector<std::string>{workingText(fares)}));
}

TEST(Changes, FuelAndProfitAfterReimport) {
    PriceInput in = vip();
    in.planRampFuelLb = 3300 + 4900;
    const Preview before = pricePreview(in, Rates{});
    in.planRampFuelLb = 3300 + 5900;
    const Preview after = pricePreview(in, Rates{});
    const auto changes = changesSince(before, {9000, 4900, 0}, after, {9000, 5900, 1000});
    ASSERT_EQ(changes.size(), 2u);
    EXPECT_EQ(changes[0].id, "fuel");
    EXPECT_EQ(changes[0].was, find(before, "fuel")->cents);
    EXPECT_EQ(changes[0].why, "Was " + formatMoneyFull(find(before, "fuel")->cents) +
                                  " before the re-import: 1,000 lb more fuel to add (extra fuel +1,000 lb)");
    EXPECT_EQ(changes[1].id, "profit");
    EXPECT_EQ(changes[1].why, formatMoneyFull(after.totalCents - before.totalCents) + " since the last import");
}

TEST(Changes, CrewAfterALongerPlan) {
    PriceInput in = passengers();
    const Preview before = pricePreview(in, Rates{});
    in.planBlockS = 6240 + 4 * 60 * 15;  // an hour longer
    const Preview after = pricePreview(in, Rates{});
    const auto changes = changesSince(before, {6240, 5900, 0}, after, {9840, 5900, 0});
    bool sawPilots = false;
    for (const LineChange& c : changes) {
        if (c.id != "pilots") continue;
        sawPilots = true;
        EXPECT_EQ(c.why, "Was " + formatMoneyFull(c.was) + " before the re-import: planned block 2:44 (was 1:44)");
    }
    EXPECT_TRUE(sawPilots);
}

TEST(WeightBars, BeforeAndAfterImport) {
    PlannedFlightView v;
    v.kind = FlightKind::Vip;
    v.cabins = {{"economy", 44}};
    v.limits.passengerWeightLb = 190;
    v.limits.bagWeightLb = 55;
    v.limits.mlwLb = 146300;
    v.limits.maxPayloadLb = 36113;
    v.emptyWeightLb = 102187;
    v.mtowLb = 174700;
    std::vector<WeightBar> bars = weightBars(v);
    ASSERT_EQ(bars.size(), 3u);
    EXPECT_EQ(bars[0].label, "Zero fuel weight");
    EXPECT_EQ(bars[0].valueLb, 102187 + 44 * 190 + 44 * 55);
    EXPECT_EQ(bars[0].limitLb, 102187 + 36113);  // MZFW
    EXPECT_EQ(bars[1].label, "Takeoff weight");
    EXPECT_FALSE(bars[1].valueLb.has_value());  // after import
    EXPECT_EQ(bars[1].limitLb, 174700);
    EXPECT_EQ(bars[2].label, "Landing weight");
    EXPECT_FALSE(bars[2].valueLb.has_value());
    EXPECT_EQ(bars[2].limitLb, 146300);

    v.plan = SimbriefPlan{};
    v.plan->rampFuelLb = 9200;
    v.plan->estLandingWeightLb = 121700;
    v.brief = PlanBrief{};
    v.brief->zfwLb = 118400;
    v.brief->taxiLb = 500;
    bars = weightBars(v);
    EXPECT_EQ(bars[0].valueLb, 118400);  // SimBrief's once it's in
    EXPECT_EQ(bars[1].valueLb, 118400 + 9200 - 500);
    EXPECT_EQ(bars[2].valueLb, 121700);
}

// D-297: the bags on board are SimBrief's when it left some behind for its weight limits.
TEST(BagsOnBoard, SimbriefsWhenItLeftSomeBehind) {
    PlannedFlightView v;
    v.kind = FlightKind::Passenger;
    v.cabins = {{"economy", 184}};
    v.limits.bagWeightLb = 55;
    EXPECT_EQ(bagsOnBoardLb(v), 10120);  // before import: passengers x bag weight
    v.plan = SimbriefPlan{};
    v.brief = PlanBrief{};
    v.brief->cargoLb = 8419;  // weights.cargo, no freight left (Dave's CCR212)
    EXPECT_EQ(bagsOnBoardLb(v), 8419);
    v.cargoLb = 419;  // freight carried: the rest is bags
    EXPECT_EQ(bagsOnBoardLb(v), 8000);
    v.brief->cargoLb = 10120 + 419;  // all on board
    EXPECT_EQ(bagsOnBoardLb(v), 10120);
    v.brief->cargoLb = 10120 + 419 + 50;  // never more than the passengers brought
    EXPECT_EQ(bagsOnBoardLb(v), 10120);
    v.brief->cargoLb = 0;  // no weights.cargo in the plan
    EXPECT_EQ(bagsOnBoardLb(v), 10120);
}

TEST(WeightBars, NoScreenshotNoEmptyWeight) {
    PlannedFlightView v;
    v.cabins = {{"economy", 10}};
    v.limits.passengerWeightLb = 190;
    v.limits.mlwLb = 146300;
    const std::vector<WeightBar> bars = weightBars(v);
    EXPECT_FALSE(bars[0].valueLb.has_value());
    EXPECT_FALSE(bars[0].limitLb.has_value());
    EXPECT_FALSE(bars[1].limitLb.has_value());
}

// Milestone 17b (R10, D-274): labels that fit the tiles whole, and GRD CREW with the crew.
TEST(DispatchReport, ShortBoardLabels) {
    const auto text = [](const char* category, const char* label) {
        return boardText({category, boardLabel(category, label), "$1", BoardRow::Tone::Cost});
    };
    EXPECT_EQ(text("economy_fares", "Economy fares"), "ECO FARES         $1");
    EXPECT_EQ(text("business_fares", "Business fares"), "BUS FARES         $1");
    EXPECT_EQ(text("first_fares", "First fares"), "1ST FARES         $1");
    EXPECT_EQ(text("atc", "ATC / navigation"), "ATC FEES          $1");
    EXPECT_EQ(text("maintenance", "Maintenance"), "MAINT FEES        $1");
    EXPECT_EQ(text("handling", "Ground crew"), "GRD CREW          $1");
}

TEST(DispatchReport, GroundCrewUnderCabinCrew) {
    const Preview p = pricePreview(passengers(), Rates{});
    const std::vector<BoardRow> rows = boardRows(p);
    const auto cabin = std::find_if(rows.begin(), rows.end(), [](const BoardRow& r) { return r.label == "Cabin crew"; });
    ASSERT_NE(cabin, rows.end());
    ASSERT_NE(cabin + 1, rows.end());
    EXPECT_EQ((cabin + 1)->id, "handling");
    EXPECT_EQ(boardText(*(cabin + 1)).substr(0, 8), "GRD CREW");
    // The ring's slices follow the board's cost rows.
    std::vector<std::string> costRows, slices;
    for (const BoardRow& r : rows) {
        if (r.tone == BoardRow::Tone::Cost) costRows.push_back(r.id);
    }
    for (const RingSlice& s : ring(p).slices) {
        if (s.id != "profit") slices.push_back(s.id);
    }
    EXPECT_EQ(slices, costRows);
}

// Every line a flight's preview can carry (pricing's and the delivery fee), at the widest value it could show, keeps
// its whole label and one blank. Opening cash, lease and lease refund are never flight lines.
TEST(DispatchReport, EveryLabelFitsTwentyTiles) {
    const std::vector<std::pair<std::string, std::string>> income{
        {"economy_fares", "Economy fares"}, {"business_fares", "Business fares"}, {"first_fares", "First fares"},
        {"vip_fares", "VIP fares"},         {"charter", "Charter"},                {"cargo", "Cargo"},
        {"self_delivery_bonus", "Self-Delivery Bonus"}};
    const std::vector<std::pair<std::string, std::string>> costs{
        {"fuel", "Fuel"},          {"landing_fee", "Landing fee"},     {"gate", "Departure / gate"},
        {"handling", "Ground crew"}, {"ga_services", "GA services"}, {"atc", "ATC / navigation"},
        {"catering", "Catering"},  {"cargo_handling", "Cargo handling"}, {"pilots", "Pilots"},
        {"flight_attendants", "Flight attendants"}, {"maintenance", "Maintenance"}, {"lease", "Lease"}};
    const auto check = [](const std::string& category, const std::string& ledgerLabel, BoardRow::Tone tone,
                          Cents cents) {
        const BoardRow row{category, boardLabel(category, ledgerLabel), boardValue(cents, tone), tone};
        std::string label = row.label;
        for (char& c : label) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        const std::string text = boardText(row);
        EXPECT_EQ(text.substr(0, label.size()), label) << category;
        EXPECT_LE(label.size() + 1 + row.value.size(), 20u) << category << ": " << text;
    };
    for (const auto& [category, label] : income) check(category, label, BoardRow::Tone::Income, 19999500);
    for (const auto& [category, label] : costs) check(category, label, BoardRow::Tone::Cost, -9999500);
}

TEST(DispatchReport, HandlingIsCrew) { EXPECT_EQ(ringFamily("handling"), "crew"); }

// Milestone 18 (D-294): the Lease line sits with the crew; a delivery's bonus is BONUS.
TEST(DispatchReport, LeaseAndBonusBoardLabels) {
    EXPECT_EQ(boardLabel("lease", "Lease"), "Lease");
    EXPECT_EQ(boardLabel("self_delivery_bonus", "Self-Delivery Bonus"), "Bonus");
    const std::string text = boardText({"lease", "Lease", "−$1,785", BoardRow::Tone::Cost});
    EXPECT_TRUE(text.starts_with("LEASE")) << text;
    EXPECT_EQ(boardText({"self_delivery_bonus", "Bonus", "+$1,000", BoardRow::Tone::Income}).substr(0, 5), "BONUS");
}

TEST(DispatchReport, LeaseInCrewRingFamily) { EXPECT_EQ(ringFamily("lease"), "crew"); }

TEST(DispatchReport, LeaseChargedOnTheActualBlockTime) {
    PriceInput in = passengers();
    in.leaseCentsPerHour = 94000;
    const Preview p = pricePreview(in, Rates{});
    ASSERT_NE(find(p, "lease"), nullptr);
    EXPECT_EQ(workingLines(*find(p, "lease"), {9200, 3300, 0, false}).back(), "Charged on the actual block time");
}

TEST(SettledMoney, LeaseChangeSaysMinutesLonger) {
    PriceInput in = passengers();
    in.planBlockS = 6840;
    in.leaseCentsPerHour = 94000;
    const Preview accepted = pricePreview(in, Rates{});
    const Preview settled = settleAccepted(accepted, 2.0, 5900, 4100);
    const auto changes = changesAtSettling(accepted, 6840, 5900, settled, 7200, 5900);
    const auto lease = std::find_if(changes.begin(), changes.end(), [](const SettledChange& c) { return c.id == "lease"; });
    ASSERT_NE(lease, changes.end());
    EXPECT_EQ(lease->why, "+$95 vs the dispatch report: 6 minutes longer than planned");
}
