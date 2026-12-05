// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey's page model (milestone 19c, D-314): the header, the leg list with its folds and chains, the selected
// leg's panel and the actions. Facts are made by hand, so no database.

#include <algorithm>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QCoreApplication>
#include <QGeoCoordinate>
#include <QStringList>
#include <QVariantMap>

#include <gtest/gtest.h>

#include "dashboard_header.h"
#include "geo.h"
#include "journey_page.h"
#include "journey_list_model.h"
#include "journey_page_model.h"
#include "journey_store.h"
#include "money.h"
#include "planned_flight.h"
#include "recorder_bridge.h"
#include "replay_planned_flight.h"

using namespace blocktime;

namespace {

struct Stop {
    const char* icao;
    double lat, lon;
};

// A hand-made journey through `stops` (the first is the start and the last leg comes back to it), its first `flown`
// legs flown; `connecting` lists 1-based connecting legs.
JourneyView handMadeJourney(const std::string& name, const std::vector<Stop>& stops, int flown, JourneyState state,
                            std::optional<std::size_t> next = std::nullopt, std::vector<int> connecting = {}) {
    JourneyView j;
    j.id = 7;
    j.name = name;
    j.layoutName = "737-800 Premium";
    j.startIcao = stops.front().icao;
    j.startName = j.startCity = std::string(stops.front().icao) + " City";
    j.state = state;
    j.nextLeg = next;
    for (std::size_t i = 0; i < stops.size(); ++i) {
        const Stop& o = stops[i];
        const Stop& d = stops[(i + 1) % stops.size()];
        JourneyLegView l;
        l.id = static_cast<std::int64_t>(i) + 1;
        l.seq = static_cast<int>(i) + 1;
        l.originIcao = o.icao;
        l.destinationIcao = d.icao;
        l.originName = l.originCity = std::string(o.icao) + " City";
        l.destinationName = l.destinationCity = std::string(d.icao) + " City";
        l.originLat = o.lat;
        l.originLon = o.lon;
        l.destLat = d.lat;
        l.destLon = d.lon;
        l.distanceNm = distanceMeters(o.lat, o.lon, d.lat, d.lon) / 1852.0;
        l.connecting = std::find(connecting.begin(), connecting.end(), l.seq) != connecting.end();
        if (static_cast<int>(i) < flown) l.flightId = 100 + static_cast<std::int64_t>(i);
        j.legs.push_back(l);
    }
    return j;
}

const std::vector<Stop> kRockies{{"KDEN", 39.86, -104.67}, {"KSLC", 40.79, -111.98}, {"KBOI", 43.56, -116.22},
                                 {"KSEA", 47.45, -122.31}};

QString nmText(double nm) { return QString::fromStdString(formatNumber(static_cast<std::int64_t>(nm + 0.5))); }


// `n` made-up stops for long journeys: "A001", "A002", ...
std::vector<Stop> manyStops(int n) {
    std::vector<Stop> out;
    static std::vector<std::string> names;
    names.resize(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        names[static_cast<std::size_t>(i)] = std::format("A{:03}", i + 1);
        out.push_back({names[static_cast<std::size_t>(i)].c_str(), 10.0 + i, 20.0 + 3 * i});
    }
    return out;
}

// Page facts around a hand-made journey: each flown leg a 3:00 block making $8,200 on Ship 4, each leg to fly a full
// 737-800 Premium (12 first, 148 economy, 7,400 lb) estimated at 3:40. Legs are numbered 1201, 1202, ...
JourneyPageFacts handMadeFacts(JourneyView j) {
    JourneyPageFacts f;
    f.role = "airliner";
    f.seatsInstalled = 160;
    const std::size_t n = j.legs.size();
    f.flown.resize(n);
    f.toFly.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        JourneyLegView& leg = j.legs[i];
        if (leg.flightNumber.empty()) leg.flightNumber = std::to_string(1200 + leg.seq);
        if (leg.flightId) {
            leg.logFlightId = "log-" + std::to_string(leg.seq);
            FlownLeg fl;
            fl.measured.journeyLegId = leg.id;
            fl.measured.flightId = *leg.flightId;
            fl.measured.blockS = 3 * 3600;
            fl.measured.distanceNm = leg.distanceNm;
            fl.flight.logFlightId = leg.logFlightId;
            fl.flight.flightNumber = leg.flightNumber;
            fl.flight.origin = leg.originIcao;
            fl.flight.arrival = fl.flight.plannedDestination = leg.destinationIcao;
            fl.flight.blockS = fl.measured.blockS;
            fl.flight.totalCents = 820000;
            fl.shipLabel = "Ship 4";
            f.flown[i] = fl;
        } else {
            LegToFly t;
            t.loads = {{{"first", 12}, {"economy", 148}}, 7400};
            t.estimatedBlockHours = 3 + 40.0 / 60.0;
            f.toFly[i] = t;
        }
    }
    f.journey = std::move(j);
    return f;
}

std::unique_ptr<JourneyPageModel> pageOf(const JourneyPageFacts& f, JourneyPageModel::Actions actions = {}) {
    auto m = std::make_unique<JourneyPageModel>(
        [f](std::int64_t id) { return id == f.journey.id ? std::optional(f) : std::nullopt; }, std::move(actions),
        QStringLiteral("XLY"));
    EXPECT_TRUE(m->open(f.journey.id));
    return m;
}

// "whole", "fold", "chain", or "leg N" (1-based) per row.
QStringList rowNames(const JourneyPageModel& m) {
    QStringList out;
    for (const QVariant& v : m.rows()) {
        const QVariantMap r = v.toMap();
        const QString kind = r["kind"].toString();
        out << (kind == "leg" ? QStringLiteral("leg %1").arg(r["seq"].toInt()) : kind);
    }
    return out;
}

QVariantMap rowOf(const JourneyPageModel& m, const QString& name) {
    const QStringList names = rowNames(m);
    const auto at = names.indexOf(name);
    return at < 0 ? QVariantMap{} : m.rows()[at].toMap();
}

}  // namespace

TEST(JourneyPageModel, HeaderAndTiles) {
    JourneyView j = handMadeJourney("Around the World", kRockies, 2, JourneyState::Flying, 2);
    j.airplaneId = 4;
    JourneyPageFacts f = handMadeFacts(j);
    f.flown[0]->measured.blockS = 3 * 3600 + 26 * 60;
    f.flown[0]->flight.totalCents = 820000;
    f.flown[1]->measured.blockS = 2 * 3600 + 10 * 60;
    f.flown[1]->flight.totalCents = -30000;
    const auto m = pageOf(f);
    EXPECT_EQ(m->journeyId(), 7);
    EXPECT_EQ(m->name(), "Around the World");
    EXPECT_EQ(m->startIcao(), "KDEN");
    EXPECT_EQ(m->startCity(), "KDEN City");
    EXPECT_EQ(m->journeyState(), "flying");
    EXPECT_EQ(m->pillText(), "Flying · Ship 4");
    EXPECT_EQ(m->legsText(), "2 / 4");
    EXPECT_EQ(m->blockText(), "5:36");
    EXPECT_EQ(m->profitText(), "$7.9k");
    EXPECT_FALSE(m->profitNegative());
    EXPECT_EQ(m->layoutText(), "737-800 Premium · 160 seats, always full");
    EXPECT_EQ(rowOf(*m, "leg 1")["sub"].toString(), "Flown · 3:26 · " + nmText(j.legs[0].distanceNm) + " nm");
    EXPECT_EQ(rowOf(*m, "leg 1")["money"].toString(), "+$8.2k");
    EXPECT_EQ(rowOf(*m, "leg 2")["money"].toString(), "−$300");
    EXPECT_TRUE(rowOf(*m, "leg 2")["moneyNegative"].toBool());
    EXPECT_EQ(rowOf(*m, "leg 3")["sub"].toString(), "Next · ~3:40 · " + nmText(j.legs[2].distanceNm) + " nm");
    EXPECT_EQ(rowOf(*m, "leg 3")["state"].toString(), "next");
    EXPECT_EQ(rowOf(*m, "leg 3")["route"].toString(), "KBOI → KSEA");
    EXPECT_EQ(rowOf(*m, "leg 3")["money"].toString(), "");
    EXPECT_EQ(rowOf(*m, "leg 4")["sub"].toString(), "~3:40 · " + nmText(j.legs[3].distanceNm) + " nm");
    EXPECT_EQ(rowOf(*m, "leg 4")["state"].toString(), "todo");

    JourneyPageFacts none = handMadeFacts(handMadeJourney("Around the World", kRockies, 0, JourneyState::Planned));
    const auto p = pageOf(none);
    EXPECT_EQ(p->blockText(), "0:00");
    EXPECT_EQ(p->profitText(), "$0");
    EXPECT_EQ(p->legsText(), "0 / 4");
    none.journey.legs[0].planned = true;
    none.journey.nextLeg = 0;
    none.journey.state = JourneyState::Flying;
    EXPECT_EQ(rowOf(*pageOf(none), "leg 1")["sub"].toString(),
              "Planned · ~3:40 · " + nmText(j.legs[0].distanceNm) + " nm");

    JourneyPageFacts bbj = f;
    bbj.role = "executive";
    bbj.seatsInstalled = 19;
    bbj.journey.layoutName = "BBJ2";
    EXPECT_EQ(pageOf(bbj)->layoutText(), "BBJ2 · 19 seats, VIP");
    JourneyPageFacts freighter = f;
    freighter.role = "freighter";
    freighter.journey.layoutName = "777F";
    EXPECT_EQ(pageOf(freighter)->layoutText(), "777F · full cargo");
}

TEST(JourneyPageModel, RowsWithChain) {
    const auto m = pageOf(handMadeFacts(handMadeJourney("Loop", kRockies, 0, JourneyState::Planned, {}, {3})));
    EXPECT_EQ(rowNames(*m), (QStringList{"whole", "leg 1", "chain", "leg 2", "leg 3", "leg 4"}));
    EXPECT_EQ(m->rows()[2].toMap()["text"].toString(), "CONNECTING · KSLC → KSEA via KBOI");
    EXPECT_FALSE(rowOf(*m, "leg 1")["inChain"].toBool());
    EXPECT_TRUE(rowOf(*m, "leg 2")["inChain"].toBool());
    EXPECT_FALSE(rowOf(*m, "leg 2")["connecting"].toBool());
    EXPECT_TRUE(rowOf(*m, "leg 3")["inChain"].toBool());
    EXPECT_TRUE(rowOf(*m, "leg 3")["connecting"].toBool());
    EXPECT_FALSE(rowOf(*m, "leg 4")["inChain"].toBool());
    EXPECT_EQ(rowOf(*m, "leg 3")["leg"].toInt(), 2);
}

TEST(JourneyPageModel, FoldsEarlyFlownLegs) {
    JourneyView j = handMadeJourney("Around the World", manyStops(32), 13, JourneyState::Flying, 13);
    j.airplaneId = 4;
    const auto m = pageOf(handMadeFacts(j));
    QStringList expected{"whole", "fold", "leg 12", "leg 13"};
    for (int seq = 14; seq <= 32; ++seq) expected << QStringLiteral("leg %1").arg(seq);
    EXPECT_EQ(rowNames(*m), expected);
    EXPECT_EQ(m->rows()[1].toMap()["text"].toString(), "▸ Legs 1–11 flown · show");
    EXPECT_EQ(rowOf(*m, "leg 13")["state"].toString(), "flown");
    EXPECT_EQ(rowOf(*m, "leg 14")["state"].toString(), "next");
    EXPECT_EQ(m->selectedRow(), 4) << "opens on the next leg";
    m->unfold();
    EXPECT_FALSE(rowNames(*m).contains("fold"));
    EXPECT_EQ(rowNames(*m).size(), 33);
    EXPECT_EQ(m->selectedRow(), 14) << "still the next leg";
}

TEST(JourneyPageModel, FoldKeepsChainsWhole) {
    JourneyView j = handMadeJourney("Loop", manyStops(12), 10, JourneyState::Flying, 10, {9});
    j.airplaneId = 4;
    const auto m = pageOf(handMadeFacts(j));
    EXPECT_EQ(rowNames(*m), (QStringList{"whole", "fold", "chain", "leg 8", "leg 9", "leg 10", "leg 11", "leg 12"}));
    EXPECT_EQ(m->rows()[1].toMap()["text"].toString(), "▸ Legs 1–7 flown · show");
}

// Review Focus 2: started at leg 4 and wrapped: nothing flown before leg 1, so no fold.
TEST(JourneyPageModel, WrappedStartDoesNotFold) {
    JourneyView j = handMadeJourney("Loop", manyStops(9), 0, JourneyState::Flying, 0);
    j.airplaneId = 4;
    for (std::size_t i = 3; i < 9; ++i) j.legs[i].flightId = 100 + static_cast<std::int64_t>(i);
    const auto m = pageOf(handMadeFacts(j));
    EXPECT_FALSE(rowNames(*m).contains("fold"));
    EXPECT_EQ(rowNames(*m).size(), 10);
    EXPECT_EQ(rowOf(*m, "leg 1")["state"].toString(), "next");
    for (int seq = 4; seq <= 9; ++seq) EXPECT_EQ(rowOf(*m, QStringLiteral("leg %1").arg(seq))["state"].toString(), "flown");
    EXPECT_EQ(m->selectedRow(), 1);
}

TEST(JourneyPageModel, OpensOnWholeWhenPlannedOrComplete) {
    EXPECT_EQ(pageOf(handMadeFacts(handMadeJourney("Loop", kRockies, 0, JourneyState::Planned)))->selectedRow(), 0);
    const auto complete = pageOf(handMadeFacts(handMadeJourney("Loop", kRockies, 4, JourneyState::Complete)));
    EXPECT_EQ(complete->selectedRow(), 0);
    EXPECT_FALSE(rowNames(*complete).contains("fold"));
    complete->select(2);
    EXPECT_EQ(complete->selectedRow(), 2);
}


// Task 4: the selected leg and the actions.
namespace {

QVariantMap detailOf(JourneyPageModel& m, const QString& row) {
    m.select(static_cast<int>(rowNames(m).indexOf(row)));
    return m.detail();
}

// "k=v" per entry of a {k, v} list, with "*" after an estimated one and "!" after a bold one.
QStringList pairs(const QVariant& list) {
    QStringList out;
    for (const QVariant& v : list.toList()) {
        const QVariantMap e = v.toMap();
        out << e["k"].toString() + "=" + e["v"].toString() + (e["estimated"].toBool() ? "*" : "") +
                   (e["bold"].toBool() ? "!" : "");
    }
    return out;
}

MoneyLine line(const char* category, const char* label, Cents cents) { return MoneyLine{category, label, cents}; }

// A flying 4-leg journey on Ship 4 with leg 1 flown in full: plan FL370, gates, services (catering missing), money.
JourneyPageFacts flownInFull() {
    JourneyView j = handMadeJourney("Around the World", kRockies, 1, JourneyState::Flying, 1);
    j.airplaneId = 4;
    JourneyPageFacts f = handMadeFacts(j);
    FlownLeg& fl = *f.flown[0];
    fl.plan = PlanFacts{12000, 15000, 37000};
    fl.flight.originParking = "Gate 23";
    fl.flight.arrivalParking = "Gate N12";
    fl.flight.blockInAt = "2026-11-26T15:00:00Z";
    fl.measured.blockS = 3 * 3600 + 26 * 60;
    fl.measured.taxiOutS = 14 * 60;
    fl.measured.taxiInS = 9 * 60;
    fl.measured.airborneS = 3 * 3600 + 3 * 60;
    fl.measured.fuelUsedLb = 15840;
    fl.measured.passengers = 160;
    fl.measured.cargoLb = 7400;
    fl.measured.deboardingBefore = {17, false};
    fl.measured.catering = {21, true};
    fl.measured.refuelling = {24, false};
    fl.measured.boarding = {26, false};
    fl.flight.income = {line("first_fares", "First fares", 1000000), line("economy_fares", "Economy fares", 2278000),
                        line("cargo", "Cargo", 410000)};
    fl.flight.costs = {line("fuel", "Fuel", -870500), line("pilots", "Pilots", -1000000),
                       line("lease", "Lease", -314000)};
    fl.flight.totalCents = 1503500;
    f.layoutShips = {{4, "Ship 4", "KSLC", "Around the World", false, false}};
    return f;
}

}  // namespace

TEST(JourneyPageModel, WholeDetail) {
    JourneyView j = handMadeJourney("Around the World", kRockies, 2, JourneyState::Flying, 2);
    j.airplaneId = 4;
    const auto m = pageOf(handMadeFacts(j));
    m->select(0);
    const QVariantMap d = m->detail();
    EXPECT_EQ(d["kind"].toString(), "whole");
    EXPECT_EQ(d["progress"].toString(),
              QString("2 of 4 legs · %1 of %2 nm")
                  .arg(nmText(j.legs[0].distanceNm + j.legs[1].distanceNm), nmText(j.totalNm())));
    EXPECT_EQ(d["mapLegs"].toList().size(), 4);
    EXPECT_EQ(d["where"].toString(), JourneyListModel::whereText(j));
}

TEST(JourneyPageModel, FlownLegDetail) {
    JourneyPageFacts f = flownInFull();
    auto m = pageOf(f);
    QVariantMap d = detailOf(*m, "leg 1");
    EXPECT_EQ(d["kind"].toString(), "flown");
    EXPECT_EQ(d["eyebrow"].toString(), "LEG 1 OF 4 · FLOWN 26 NOV · SHIP 4");
    EXPECT_EQ(d["title"].toString(), "KDEN City → KSLC City");
    const QString start = "XLY 1201 · KDEN → KSLC · " + nmText(f.journey.legs[0].distanceNm) + " nm";
    EXPECT_EQ(d["sub"].toString(), start + " · FL370 · Gate 23 → Gate N12");
    EXPECT_EQ(d["logFlightId"].toString(), "log-1");
    EXPECT_EQ(pairs(d["times"]),
              (QStringList{"Block=3:26", "Taxi out / in=14 / 9 min", "Airborne=3:03", "Fuel used=15,840 lb"}));
    EXPECT_EQ(pairs(d["ground"]), (QStringList{"Deboarding (leg 4)=17 min", "Catering=21 min*", "Refuelling=24 min",
                                               "Boarding=26 min"}));
    EXPECT_EQ(pairs(d["money"]), (QStringList{"Fares (160 passengers)=$32,780", "Cargo 7,400 lb=$4,100",
                                              "Fuel=−$8,705", "Crew, fees, lease=−$13,140",
                                              "Profit=$15,035!"}));
    EXPECT_TRUE(d["money"].toList()[2].toMap()["negative"].toBool());

    f.flown[0]->flight.originParking = "";
    EXPECT_TRUE(detailOf(*pageOf(f), "leg 1")["sub"].toString().endsWith("· FL370 · to Gate N12"));
    f.flown[0]->flight.originParking = "Gate 23";
    f.flown[0]->flight.arrivalParking = "";
    EXPECT_TRUE(detailOf(*pageOf(f), "leg 1")["sub"].toString().endsWith("· FL370 · from Gate 23"));
}

// Review Focus 4: nothing extra stored.
TEST(JourneyPageModel, BareFlownLeg) {
    JourneyView j = handMadeJourney("Loop", kRockies, 1, JourneyState::Paused, 1);
    JourneyPageFacts f = handMadeFacts(j);
    f.flown[0]->flight.totalCents = 0;
    const auto m = pageOf(f);
    const QVariantMap d = detailOf(*m, "leg 1");
    EXPECT_EQ(d["sub"].toString(), "XLY 1201 · KDEN → KSLC · " + nmText(j.legs[0].distanceNm) + " nm");
    EXPECT_EQ(pairs(d["money"]), (QStringList{"Profit=$0!"}));
}

TEST(JourneyPageModel, ToFlyDetail) {
    JourneyPageFacts f = flownInFull();
    Preview p;
    p.income = {line("first_fares", "First fares", 1000000), line("economy_fares", "Economy fares", 2000000),
                line("cargo", "Cargo", 400000)};
    p.costs = {line("pilots", "Pilots", -1000000)};
    p.totalCents = 2400000;
    f.toFly[1]->money = p;
    const auto m = pageOf(f);
    const QVariantMap d = detailOf(*m, "leg 2");
    EXPECT_EQ(d["kind"].toString(), "toFly");
    EXPECT_EQ(d["eyebrow"].toString(), "LEG 2 OF 4 · NEXT");
    EXPECT_EQ(d["sub"].toString(), "XLY 1202 · KSLC → KBOI · " + nmText(f.journey.legs[1].distanceNm) + " nm");
    EXPECT_EQ(pairs(d["load"]), (QStringList{"First=12 passengers", "Economy=148 passengers", "Cargo=7,400 lb"}));
    EXPECT_EQ(d["loadNote"].toString(), "");
    EXPECT_EQ(d["block"].toString(), "~3:40");
    EXPECT_EQ(d["ground"].toString(), "Full turnaround before it: deboarding, catering, refuelling, boarding");
    EXPECT_EQ(pairs(d["money"]), (QStringList{"Fares (160 passengers)=$30,000", "Cargo 7,400 lb=$4,000",
                                              "Crew, fees, lease=−$10,000", "Profit before fuel=$24,000!"}));
    EXPECT_EQ(d["moneyNote"].toString(), "Fuel: once SimBrief plans it");
    EXPECT_EQ(detailOf(*m, "leg 3")["eyebrow"].toString(), "LEG 3 OF 4 · TO FLY");
    const QVariantMap none = detailOf(*m, "leg 4");
    EXPECT_TRUE(none["money"].toList().isEmpty());
    EXPECT_EQ(none["moneyNote"].toString(), "Add the layout's SimBrief profile to see the money.");
}

TEST(JourneyPageModel, ConnectingLegDetail) {
    JourneyView j = handMadeJourney("Loop", kRockies, 1, JourneyState::Flying, 1, {2});
    j.airplaneId = 4;
    JourneyPageFacts f = handMadeFacts(j);
    f.toFly[1]->carriedFromLeg = 0;
    f.toFly[1]->carriedAsFlown = true;
    auto m = pageOf(f);
    QVariantMap d = detailOf(*m, "leg 2");
    EXPECT_EQ(d["loadNote"].toString(), "Carried from KDEN: leg 1's load as flown");
    EXPECT_EQ(d["ground"].toString(), "Connecting stop: catering and refuelling only");
    f.toFly[1]->carriedAsFlown = false;
    EXPECT_EQ(detailOf(*pageOf(f), "leg 2")["loadNote"].toString(), "Carried from KDEN: leg 1's full load");

    // Flown, a connecting leg shows only catering and refuelling.
    JourneyView k = handMadeJourney("Loop", kRockies, 2, JourneyState::Flying, 2, {2});
    k.airplaneId = 4;
    JourneyPageFacts g = handMadeFacts(k);
    g.flown[1]->measured.catering = {10, false};
    g.flown[1]->measured.refuelling = {12, false};
    EXPECT_EQ(pairs(detailOf(*pageOf(g), "leg 2")["ground"]), (QStringList{"Catering=10 min", "Refuelling=12 min"}));
}

TEST(JourneyPageModel, ButtonsByState) {
    const auto planned = pageOf(handMadeFacts(handMadeJourney("Loop", kRockies, 0, JourneyState::Planned)));
    EXPECT_EQ(planned->mainAction(), "start");
    EXPECT_EQ(planned->mainText(), "Start");
    EXPECT_TRUE(planned->canEdit());
    EXPECT_TRUE(planned->canDelete());
    EXPECT_FALSE(planned->canPause());

    JourneyView fj = handMadeJourney("Loop", kRockies, 1, JourneyState::Flying, 1);
    fj.airplaneId = 4;
    const auto flying = pageOf(handMadeFacts(fj));
    EXPECT_EQ(flying->mainAction(), "continue");
    EXPECT_EQ(flying->mainText(), "Continue Journey");
    EXPECT_EQ(flying->airplaneId(), 4);
    EXPECT_TRUE(flying->canPause());
    EXPECT_TRUE(flying->canDelete());
    EXPECT_TRUE(flying->canEdit());

    const auto paused = pageOf(handMadeFacts(handMadeJourney("Loop", kRockies, 1, JourneyState::Paused, 1)));
    EXPECT_EQ(paused->mainAction(), "resume");
    EXPECT_EQ(paused->mainText(), "Resume");
    EXPECT_FALSE(paused->canPause());

    const auto complete = pageOf(handMadeFacts(handMadeJourney("Loop", kRockies, 4, JourneyState::Complete)));
    EXPECT_EQ(complete->mainAction(), "");
    EXPECT_FALSE(complete->canEdit());
    EXPECT_TRUE(complete->canDelete());
    EXPECT_FALSE(complete->canPause());
}

// Review Focus 3.
TEST(JourneyPageModel, PlannedLegHidesPauseAndDelete) {
    JourneyView j = handMadeJourney("Loop", kRockies, 1, JourneyState::Flying, 1);
    j.airplaneId = 4;
    j.legs[1].planned = true;
    JourneyPageModel::Actions a;
    a.pause = [](std::int64_t, std::string* error) {
        *error = "Cancel the planned flight XLY 1205 first.";
        return false;
    };
    const auto m = pageOf(handMadeFacts(j), a);
    EXPECT_EQ(m->mainAction(), "yourFlight");
    EXPECT_EQ(m->mainText(), "Your flight");
    EXPECT_FALSE(m->canPause());
    EXPECT_FALSE(m->canDelete());
    int changes = 0;
    QObject::connect(m.get(), &JourneyPageModel::journeyChanged, [&] { ++changes; });
    EXPECT_FALSE(m->pause());
    EXPECT_EQ(m->message(), "Cancel the planned flight XLY 1205 first.");
    EXPECT_EQ(changes, 0);
}

TEST(JourneyPageModel, StartPicksAShip) {
    auto facts = std::make_shared<JourneyPageFacts>(
        handMadeFacts(handMadeJourney("Loop", kRockies, 0, JourneyState::Planned)));
    facts->canFly = {{4, "Ship 4", "KDEN", "", false, false}};
    std::vector<std::pair<std::int64_t, std::int64_t>> started;
    JourneyPageModel::Actions a;
    a.start = [&](std::int64_t journey, std::int64_t ship, std::string*) {
        started.emplace_back(journey, ship);
        facts->journey.airplaneId = ship;
        facts->journey.state = JourneyState::Flying;
        facts->journey.nextLeg = 0;
        return true;
    };
    JourneyPageModel m([facts](std::int64_t) { return std::optional(*facts); }, a, "XLY");
    ASSERT_TRUE(m.open(7));
    int changes = 0;
    QObject::connect(&m, &JourneyPageModel::journeyChanged, [&] { ++changes; });
    m.chooseShip();
    EXPECT_TRUE(m.choosing());
    ASSERT_EQ(m.shipChoices().size(), 1);
    EXPECT_EQ(m.shipChoices()[0].toMap()["airplaneId"].toLongLong(), 4);
    EXPECT_EQ(m.shipChoices()[0].toMap()["text"].toString(), "Ship 4 at KDEN");
    EXPECT_EQ(m.noShipText(), "");
    EXPECT_TRUE(m.pickShip(4));
    EXPECT_EQ(started, (std::vector<std::pair<std::int64_t, std::int64_t>>{{7, 4}}));
    EXPECT_EQ(changes, 1);
    EXPECT_FALSE(m.choosing());
    EXPECT_EQ(m.mainAction(), "continue") << "the page reads the journey again";
}

// Review Focus 5.
TEST(JourneyPageModel, NoShipExplained) {
    JourneyPageFacts f = handMadeFacts(handMadeJourney("Loop", kRockies, 0, JourneyState::Planned));
    f.layoutShips = {{4, "Ship 4", "KSEA", "", false, false},
                     {6, "Ship 6", "BIKF", "Demo North Atlantic", false, false},
                     {7, "Ship 7", "KDEN", "", true, false},
                     {8, "Ship 8", "KBFI", "", false, true}};
    auto m = pageOf(f);
    m->chooseShip();
    EXPECT_TRUE(m->choosing());
    EXPECT_TRUE(m->shipChoices().isEmpty());
    EXPECT_EQ(m->noShipText(), "No 737-800 Premium can start it here: Ship 4 is at KSEA, Ship 6 is on Demo North "
                               "Atlantic, Ship 7 has a planned flight, Ship 8 is awaiting delivery.");

    JourneyPageFacts p = handMadeFacts(handMadeJourney("Loop", kRockies, 1, JourneyState::Paused, 2));
    p.layoutShips = {{4, "Ship 4", "KSEA", "", false, false}};
    m = pageOf(p);
    m->chooseShip();
    EXPECT_EQ(m->noShipText(), "No 737-800 Premium can resume it at KBOI: Ship 4 is at KSEA.");

    f.layoutShips.clear();
    m = pageOf(f);
    m->chooseShip();
    EXPECT_EQ(m->noShipText(), "No 737-800 Premium in the fleet: lease one on Fleet.");
    m->cancelChoice();
    EXPECT_FALSE(m->choosing());
}

TEST(JourneyPageModel, DeleteAsksFirst) {
    JourneyPageFacts f = flownInFull();
    std::vector<std::int64_t> removed;
    JourneyPageModel::Actions a;
    a.remove = [&](std::int64_t journey, std::string*) {
        removed.push_back(journey);
        return true;
    };
    const auto m = pageOf(f, a);
    int deleted = 0;
    QObject::connect(m.get(), &JourneyPageModel::deleted, [&] { ++deleted; });
    m->askDelete();
    EXPECT_TRUE(m->confirmingDelete());
    EXPECT_EQ(m->deleteQuestion(), "Delete Around the World?");
    EXPECT_EQ(m->deleteText(), "Its 1 flown leg stays in Flights and Money. Ship 4 stays parked at KSLC.");
    EXPECT_TRUE(m->confirmDelete());
    EXPECT_EQ(removed, std::vector<std::int64_t>{7});
    EXPECT_EQ(deleted, 1);
    EXPECT_FALSE(m->confirmingDelete());

    JourneyView many = handMadeJourney("Loop", kRockies, 3, JourneyState::Paused, 3);
    const auto p = pageOf(handMadeFacts(many), a);
    p->askDelete();
    EXPECT_EQ(p->deleteText(), "Its 3 flown legs stay in Flights and Money.");
    const auto none = pageOf(handMadeFacts(handMadeJourney("Loop", kRockies, 0, JourneyState::Planned)), a);
    none->askDelete();
    EXPECT_EQ(none->deleteText(), "Nothing has been flown.");
    none->cancelDelete();
    EXPECT_FALSE(none->confirmingDelete());
}

// Task 6 (D-314): Live's header line for a journey leg.
TEST(DashboardHeader, JourneyText) {
    static int argc = 1;
    static char name[] = "blocktime-qt-tests";
    static char* argv[] = {name, nullptr};
    if (!QCoreApplication::instance()) static QCoreApplication app(argc, argv);
    PlannedFlightView v;
    v.airplaneId = 1;
    v.origin = "KSAN";
    v.destination = "KLAS";
    v.originCity = "San Diego";
    v.destinationCity = "Las Vegas";
    v.flightNumber = "1231";
    v.route = {{32.7336, -117.19}, {36.08, -115.152}};
    {
        RecorderBridge b;
        ReplayPlannedFlight f(v, b, "2026-11-25T20:22:00.000Z");
        DashboardHeader h(b, f, "XLY", "Soxxly Airlines");
        EXPECT_EQ(h.journeyText(), "");
    }
    v.journeyName = "Around the World";
    v.legNumber = 14;
    v.legCount = 32;
    RecorderBridge b;
    ReplayPlannedFlight f(v, b, "2026-11-25T20:22:00.000Z");
    DashboardHeader h(b, f, "XLY", "Soxxly Airlines");
    EXPECT_EQ(h.journeyText(), "Around the World · leg 14 of 32");
}

// Review fixes (D-315).
TEST(JourneyPageModel, OpenClearsTheLastJourneysQuestion) {
    JourneyPageFacts a = handMadeFacts(handMadeJourney("Loop", kRockies, 0, JourneyState::Planned));
    JourneyPageFacts b = a;
    b.journey.id = 8;
    b.journey.name = "Other";
    JourneyPageModel::Actions actions;
    actions.pause = [](std::int64_t, std::string* error) {
        *error = "No.";
        return false;
    };
    JourneyPageModel m([&](std::int64_t id) { return id == 7 ? std::optional(a) : std::optional(b); }, actions, "XLY");
    ASSERT_TRUE(m.open(7));
    m.askDelete();
    ASSERT_TRUE(m.confirmingDelete());
    ASSERT_TRUE(m.open(8));
    EXPECT_FALSE(m.confirmingDelete());
    m.chooseShip();
    m.pause();
    ASSERT_EQ(m.message(), "No.");
    ASSERT_TRUE(m.open(7));
    EXPECT_FALSE(m.choosing());
    EXPECT_EQ(m.message(), "");
}

TEST(JourneyPageModel, HeadingsFromTheLoad) {
    JourneyView j = handMadeJourney("Loop", kRockies, 1, JourneyState::Flying, 1, {2});
    j.airplaneId = 4;
    JourneyPageFacts f = handMadeFacts(j);
    f.toFly[1]->carriedFromLeg = 0;
    f.toFly[1]->carriedAsFlown = true;
    auto m = pageOf(f);
    QVariantMap d = detailOf(*m, "leg 2");
    EXPECT_EQ(d["loadHeading"].toString(), "Load, carried");
    EXPECT_EQ(d["moneyHeading"].toString(), "Money at this load");
    d = detailOf(*m, "leg 3");
    EXPECT_EQ(d["loadHeading"].toString(), "Load, always full");
    EXPECT_EQ(d["moneyHeading"].toString(), "Money at full load");

    JourneyPageFacts p = handMadeFacts(handMadeJourney("Loop", kRockies, 1, JourneyState::Paused, 1));
    p.canFly = {{4, "Ship 4", "KSLC", "", false, false}};
    m = pageOf(p);
    m->chooseShip();
    EXPECT_EQ(m->choiceText(), "Resume with:");
    JourneyPageFacts s = handMadeFacts(handMadeJourney("Loop", kRockies, 0, JourneyState::Planned));
    s.canFly = {{4, "Ship 4", "KDEN", "", false, false}};
    m = pageOf(s);
    m->chooseShip();
    EXPECT_EQ(m->choiceText(), "Start with:");
    s.canFly.clear();
    m = pageOf(s);
    m->chooseShip();
    EXPECT_EQ(m->choiceText(), m->noShipText());
}

namespace {

const std::vector<Stop> kFive{{"KDEN", 39.86, -104.67}, {"KSLC", 40.79, -111.98}, {"KBOI", 43.56, -116.22},
                              {"KSEA", 47.45, -122.31}, {"KPDX", 45.59, -122.60}};

// {airplaneId, text, clickable} per ship as "4 Ship 4 1".
QStringList shipsOf(const QVariant& list) {
    QStringList out;
    for (const QVariant& v : list.toList()) {
        const QVariantMap s = v.toMap();
        out << QStringLiteral("%1 %2 %3")
                   .arg(s["airplaneId"].toLongLong())
                   .arg(s["text"].toString())
                   .arg(s["clickable"].toBool() ? 1 : 0);
    }
    return out;
}

// flyRequested's arguments, and how often journeyChanged fired.
struct FlySpy {
    explicit FlySpy(JourneyPageModel* m) {
        QObject::connect(m, &JourneyPageModel::flyRequested, [this](qint64 ship, int leg) { calls.emplace_back(ship, leg); });
        QObject::connect(m, &JourneyPageModel::journeyChanged, [this] { ++wrote; });
    }
    int count() const { return static_cast<int>(calls.size()); }
    std::vector<std::pair<qint64, int>> calls;
    int wrote = 0;
};

LayoutShip idleAt(std::int64_t id, const char* icao) { return {id, "Ship " + std::to_string(id), icao, "", false, false}; }

}  // namespace

// D-317: which ships a leg lists, and which are clickable.
TEST(JourneyPageModel, ShipsOnPlannedLegs) {
    JourneyPageFacts f = handMadeFacts(handMadeJourney("Loop", kFive, 0, JourneyState::Planned));
    f.layoutShips = {idleAt(4, "KDEN"), idleAt(6, "KBOI"), {7, "Ship 7", "KBOI", "Other", false, false}};
    auto m = pageOf(f);
    EXPECT_EQ(shipsOf(rowOf(*m, "leg 1")["ships"]), QStringList{"4 Ship 4 1"});
    EXPECT_EQ(shipsOf(rowOf(*m, "leg 3")["ships"]), QStringList{"6 Ship 6 1"});
    EXPECT_TRUE(shipsOf(rowOf(*m, "leg 2")["ships"]).isEmpty());
    const QVariantMap d = detailOf(*m, "leg 3");
    EXPECT_EQ(shipsOf(d["ships"]), QStringList{"6 Ship 6 1"});
    EXPECT_EQ(d["leg"].toInt(), 2);
    EXPECT_EQ(d["shipsText"].toString(), "Parked at KBOI:");
    EXPECT_EQ(detailOf(*m, "leg 2")["shipsText"].toString(), "") << "no ships, no line";
}

TEST(JourneyPageModel, ConnectingLegListsOnlyItsShip) {
    JourneyView j = handMadeJourney("Loop", kFive, 1, JourneyState::Flying, 1, {2});
    j.airplaneId = 4;
    JourneyPageFacts f = handMadeFacts(j);
    f.layoutShips = {{4, "Ship 4", "KSLC", "Loop", false, false}, idleAt(6, "KSLC")};
    auto m = pageOf(f);
    EXPECT_EQ(shipsOf(rowOf(*m, "leg 2")["ships"]), QStringList{"4 Ship 4 1"});
}

TEST(JourneyPageModel, PausedOnlyNextLegClickable) {
    JourneyPageFacts f = handMadeFacts(handMadeJourney("Loop", kFive, 2, JourneyState::Paused, 2));
    f.layoutShips = {idleAt(6, "KBOI"), idleAt(8, "KPDX")};
    auto m = pageOf(f);
    EXPECT_EQ(shipsOf(rowOf(*m, "leg 3")["ships"]), QStringList{"6 Ship 6 1"});
    EXPECT_EQ(shipsOf(rowOf(*m, "leg 5")["ships"]), QStringList{"8 Ship 8 0"});
}

TEST(JourneyPageModel, FlyingOtherShipsDimmed) {
    JourneyView j = handMadeJourney("Loop", kFive, 2, JourneyState::Flying, 2);
    j.airplaneId = 4;
    JourneyPageFacts f = handMadeFacts(j);
    f.layoutShips = {{4, "Ship 4", "KBOI", "Loop", false, false}, idleAt(6, "KBOI")};
    auto m = pageOf(f);
    EXPECT_EQ(shipsOf(rowOf(*m, "leg 3")["ships"]), (QStringList{"4 Ship 4 1", "6 Ship 6 0"}));
}

TEST(JourneyPageModel, FlownLegsListNoShips) {
    JourneyView j = handMadeJourney("Loop", kFive, 2, JourneyState::Flying, 2);
    j.airplaneId = 4;
    JourneyPageFacts f = handMadeFacts(j);
    f.layoutShips = {{4, "Ship 4", "KBOI", "Loop", false, false}, idleAt(6, "KDEN"), idleAt(8, "KSLC")};
    auto m = pageOf(f);
    EXPECT_TRUE(shipsOf(rowOf(*m, "leg 1")["ships"]).isEmpty());
    EXPECT_TRUE(shipsOf(rowOf(*m, "leg 2")["ships"]).isEmpty());

    JourneyPageFacts c = handMadeFacts(handMadeJourney("Loop", kFive, 5, JourneyState::Complete));
    c.layoutShips = {idleAt(6, "KDEN")};
    m = pageOf(c);
    for (const QVariant& r : m->rows()) {
        if (r.toMap()["kind"].toString() == "leg") EXPECT_TRUE(r.toMap()["ships"].toList().isEmpty());
    }
}

TEST(JourneyPageModel, FlyLegStartsThenRequests) {
    auto facts = std::make_shared<JourneyPageFacts>(
        handMadeFacts(handMadeJourney("Loop", kFive, 0, JourneyState::Planned)));
    facts->layoutShips = {idleAt(6, "KBOI")};
    std::vector<std::pair<std::int64_t, std::int64_t>> started;
    bool refuse = false;
    JourneyPageModel::Actions a;
    a.start = [&](std::int64_t journey, std::int64_t ship, std::string* error) {
        if (refuse) {
            *error = "nope";
            return false;
        }
        started.emplace_back(journey, ship);
        return true;
    };
    a.resume = [&](std::int64_t, std::int64_t, std::string*) {
        ADD_FAILURE() << "resume on a planned journey";
        return false;
    };
    JourneyPageModel m([facts](std::int64_t) { return std::optional(*facts); }, a, "XLY");
    ASSERT_TRUE(m.open(7));
    FlySpy fly(&m);
    EXPECT_TRUE(m.flyLeg(2, 6));
    EXPECT_EQ(started, (std::vector<std::pair<std::int64_t, std::int64_t>>{{7, 6}}));
    ASSERT_EQ(fly.count(), 1);
    EXPECT_EQ(fly.calls[0], (std::pair<qint64, int>{6, 2}));
    EXPECT_EQ(fly.wrote, 1);

    refuse = true;
    EXPECT_FALSE(m.flyLeg(2, 6));
    EXPECT_EQ(m.message(), "nope");
    EXPECT_EQ(fly.count(), 1);
}

TEST(JourneyPageModel, FlyLegResumes) {
    JourneyPageFacts f = handMadeFacts(handMadeJourney("Loop", kFive, 2, JourneyState::Paused, 2));
    f.layoutShips = {idleAt(6, "KBOI")};
    int starts = 0, resumes = 0;
    JourneyPageModel::Actions a;
    a.start = [&](std::int64_t, std::int64_t, std::string*) { return ++starts > 0; };
    a.resume = [&](std::int64_t, std::int64_t, std::string*) { return ++resumes > 0; };
    auto m = pageOf(f, a);
    FlySpy fly(m.get());
    EXPECT_TRUE(m->flyLeg(2, 6));
    EXPECT_EQ(resumes, 1);
    EXPECT_EQ(starts, 0);
    EXPECT_EQ(fly.count(), 1);
}

// Review Focus 5.
TEST(JourneyPageModel, PlannedNextLegNotClickable) {
    JourneyView j = handMadeJourney("Loop", kFive, 2, JourneyState::Flying, 2);
    j.airplaneId = 4;
    j.legs[2].planned = true;
    JourneyPageFacts f = handMadeFacts(j);
    f.layoutShips = {{4, "Ship 4", "KBOI", "Loop", true, false}};
    int calls = 0;
    JourneyPageModel::Actions a;
    a.start = a.resume = [&](std::int64_t, std::int64_t, std::string*) { return ++calls > 0; };
    auto m = pageOf(f, a);
    EXPECT_EQ(shipsOf(rowOf(*m, "leg 3")["ships"]), QStringList{"4 Ship 4 0"});
    FlySpy fly(m.get());
    EXPECT_FALSE(m->flyLeg(2, 4));
    EXPECT_FALSE(m->message().isEmpty());
    EXPECT_EQ(fly.count(), 0);
    EXPECT_EQ(calls, 0);
}

TEST(JourneyPageModel, FlyingFlyLegContinuesWithoutAnAction) {
    JourneyView j = handMadeJourney("Loop", kFive, 2, JourneyState::Flying, 2);
    j.airplaneId = 4;
    JourneyPageFacts f = handMadeFacts(j);
    f.layoutShips = {{4, "Ship 4", "KBOI", "Loop", false, false}};
    int calls = 0;
    JourneyPageModel::Actions a;
    a.start = a.resume = [&](std::int64_t, std::int64_t, std::string*) { return ++calls > 0; };
    auto m = pageOf(f, a);
    FlySpy fly(m.get());
    EXPECT_TRUE(m->flyLeg(2, 4));
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(fly.count(), 1);
    EXPECT_EQ(fly.wrote, 0);
}

TEST(JourneyPageModel, RouteLegs) {
    JourneyView j = handMadeJourney("Loop", kFive, 2, JourneyState::Flying, 2);
    j.airplaneId = 4;
    auto m = pageOf(handMadeFacts(j));
    const QVariantList whole = detailOf(*m, "whole")["routeLegs"].toList();
    ASSERT_EQ(whole.size(), 5);
    std::size_t dots = 0;
    for (int i = 0; i < 5; ++i) {
        const QVariantMap leg = whole[i].toMap();
        const QVariantList line = leg["line"].toList(), legDots = leg["dots"].toList();
        if (i < 2) {
            EXPECT_GE(line.size(), 2) << i;
            EXPECT_TRUE(legDots.isEmpty()) << i;
        } else {
            EXPECT_TRUE(line.isEmpty()) << i;
            ASSERT_FALSE(legDots.isEmpty()) << i;
            const QGeoCoordinate first = legDots.front().value<QGeoCoordinate>();
            EXPECT_NEAR(first.latitude(), kFive[static_cast<std::size_t>(i)].lat, 1e-6);
            EXPECT_NEAR(first.longitude(), kFive[static_cast<std::size_t>(i)].lon, 1e-6);
            dots += static_cast<std::size_t>(legDots.size());
        }
    }
    EXPECT_GT(dots, 100u);
    EXPECT_LT(dots, 320u);
    const QVariantList leg = detailOf(*m, "leg 4")["routeLegs"].toList();
    ASSERT_EQ(leg.size(), 1);
    EXPECT_EQ(leg[0].toMap()["dots"].toList().size(), 41);
    EXPECT_TRUE(leg[0].toMap()["line"].toList().isEmpty());
    EXPECT_TRUE(whole[0].toMap()["runs"].toList().isEmpty()) << "a flown leg without a stored track";
}

// A flown leg with a stored track is drawn as flown, in altitude bands, like Flights' map (D-327).
TEST(JourneyPageModel, RouteLegsFlownTrackInAltitudeBands) {
    JourneyView j = handMadeJourney("Loop", kFive, 2, JourneyState::Flying, 2);
    j.airplaneId = 4;
    JourneyPageFacts f = handMadeFacts(j);
    f.flown[0]->track = {{32.73, -117.19, 0}, {33.5, -117.0, 20000}, {37.0, -119.0, 36000},
                         {44.0, -121.0, 36000}, {47.4, -122.3, 0}};
    auto m = pageOf(f);
    const QVariantMap leg = detailOf(*m, "whole")["routeLegs"].toList()[0].toMap();
    const QVariantList runs = leg["runs"].toList();
    ASSERT_GE(runs.size(), 2);
    QStringList bands;
    for (const QVariant& r : runs) bands << r.toMap()["band"].toString();
    EXPECT_TRUE(bands.contains("cruise")) << bands.join(',').toStdString();
    const QGeoCoordinate first = runs.front().toMap()["path"].toList().front().value<QGeoCoordinate>();
    EXPECT_NEAR(first.latitude(), 32.73, 1e-6);
    EXPECT_GE(leg["line"].toList().size(), 2) << "the great circle stays, to frame the map";
}

// Review: a click mustn't start the journey when the form can't open, because another flight is planned.
TEST(JourneyPageModel, FlyLegRefusedWhileAFlightIsPlanned) {
    JourneyPageFacts f = handMadeFacts(handMadeJourney("Loop", kFive, 0, JourneyState::Planned));
    f.layoutShips = {idleAt(6, "KBOI")};
    int starts = 0;
    JourneyPageModel::Actions a;
    a.start = [&](std::int64_t, std::int64_t, std::string*) { return ++starts > 0; };
    a.plannedFlight = [] { return std::string("XLY 77 KSAN–KBFI"); };
    auto m = pageOf(f, a);
    FlySpy fly(m.get());
    EXPECT_FALSE(m->flyLeg(2, 6));
    EXPECT_EQ(m->message(), "Flight XLY 77 KSAN–KBFI is already planned: cancel it before flying a leg.");
    EXPECT_EQ(starts, 0);
    EXPECT_EQ(fly.count(), 0);
    EXPECT_EQ(fly.wrote, 0);
}

// Review: started on a clicked chain start, the form closed without dispatching, the same click works again (D-317).
TEST(JourneyPageModel, FlyingChosenLegClickableAgain) {
    const std::vector<Stop> twoChains{{"KSAN", 32.73, -117.19}, {"KSLC", 40.79, -111.98}, {"KABQ", 35.04, -106.61},
                                      {"KSLC", 40.79, -111.98}, {"KBOS", 42.36, -71.01}};
    JourneyView j = handMadeJourney("Loop", twoChains, 0, JourneyState::Flying, 1);
    j.airplaneId = 4;
    JourneyPageFacts f = handMadeFacts(j);
    f.layoutShips = {{4, "Ship 4", "KSLC", "Loop", false, false}};
    auto m = pageOf(f);
    EXPECT_EQ(shipsOf(rowOf(*m, "leg 2")["ships"]), QStringList{"4 Ship 4 1"});
    EXPECT_EQ(shipsOf(rowOf(*m, "leg 4")["ships"]), QStringList{"4 Ship 4 1"});
    FlySpy fly(m.get());
    EXPECT_TRUE(m->flyLeg(3, 4));
    ASSERT_EQ(fly.count(), 1);
    EXPECT_EQ(fly.calls[0], (std::pair<qint64, int>{4, 3}));
}

// Hovering a row lights up its legs on the whole journey's map: a chain's every leg (D-320).
TEST(JourneyPageModel, RowsNameTheLegsTheyLightUp) {
    const auto m = pageOf(handMadeFacts(handMadeJourney("Loop", kRockies, 0, JourneyState::Planned, {}, {3})));
    EXPECT_EQ(rowOf(*m, "leg 1")["group"].toList(), (QVariantList{0}));
    EXPECT_EQ(rowOf(*m, "leg 2")["group"].toList(), (QVariantList{1, 2}));
    EXPECT_EQ(rowOf(*m, "leg 3")["group"].toList(), (QVariantList{1, 2}));
    EXPECT_EQ(m->rows()[2].toMap()["group"].toList(), (QVariantList{1, 2})) << "the chain's heading";
    EXPECT_TRUE(m->rows()[0].toMap()["group"].toList().isEmpty()) << "whole journey";
    const QVariantList route = detailOf(*m, "whole")["routeLegs"].toList();
    ASSERT_EQ(route.size(), 4);
    EXPECT_EQ(route[3].toMap()["leg"].toInt(), 3);
}

// --- Milestone 21: a rotation's section on a complete journey's page (D-328, D-338) ----------------------------------

namespace {

// A complete four-leg journey on the rotation West Coast Hops: Ship 1 flying it from KPHX, Ship 2 paused at KOAK,
// Ship 3 parked at KSLC free to join.
JourneyPageFacts rotationFacts() {
    JourneyPageFacts f = handMadeFacts(handMadeJourney("West Coast Hops", kRockies, 4, JourneyState::Complete));
    RotationView r;
    r.journeyId = f.journey.id;
    r.name = f.journey.name;
    r.complete = true;
    r.offersBellyCargo = true;
    r.bellyCargo = true;
    r.maxShips = 3;
    r.ships = {RotationShip{1, "Ship 1", "KPHX", RotationShipState::Active},
               RotationShip{2, "Ship 2", "KOAK", RotationShipState::Paused}};
    f.rotation = r;
    f.canJoin = {LayoutShip{3, "Ship 3", "KSLC", "", false, false}};
    return f;
}

HistoryLeg historyLeg(const char* number, bool onTime, Cents net) {
    HistoryLeg l;
    l.flightNumber = number;
    l.originIcao = "KSLC";
    l.destinationIcao = "KPHX";
    l.scheduledIn = "2026-12-04T16:00:00Z";
    l.blockOut = "2026-12-04T14:20:00Z";
    l.blockIn = onTime ? "2026-12-04T16:05:00Z" : "2026-12-04T16:40:00Z";
    l.shipLabel = "Ship 1";
    l.onTime = onTime;
    l.netCents = net;
    return l;
}

}  // namespace

TEST(JourneyPageModel, RotationSection) {
    std::vector<std::pair<std::int64_t, std::int64_t>> assigned;
    std::vector<std::int64_t> resumed;
    JourneyPageModel::Actions actions;
    actions.assign = [&](std::int64_t journey, std::int64_t ship, std::string*) {
        assigned.emplace_back(journey, ship);
        return true;
    };
    actions.resumeShip = [&](std::int64_t ship, std::string*) {
        resumed.push_back(ship);
        return true;
    };
    actions.pauseShip = [](std::int64_t, std::string* error) {
        *error = "Ship 1 is already paused.";
        return false;
    };
    auto m = pageOf(rotationFacts(), actions);
    QVariantMap r = m->rotation();
    EXPECT_TRUE(r["shown"].toBool());
    EXPECT_EQ(r["shipsText"].toString(), "2 of 3 ships");
    EXPECT_TRUE(r["canAssign"].toBool());
    EXPECT_EQ(r["assignText"].toString(), "Assign ship");
    EXPECT_TRUE(r["offersBellyCargo"].toBool());
    EXPECT_TRUE(r["bellyCargo"].toBool());
    const QVariantList ships = r["ships"].toList();
    ASSERT_EQ(ships.size(), 2);
    const QVariantMap one = ships[0].toMap(), two = ships[1].toMap();
    EXPECT_EQ(one["text"].toString(), QString::fromUtf8("Ship 1 · Flying · at KPHX"));
    EXPECT_TRUE(one["canPause"].toBool());
    EXPECT_FALSE(one["canResume"].toBool());
    EXPECT_TRUE(one["canRemove"].toBool());
    EXPECT_EQ(two["text"].toString(), QString::fromUtf8("Ship 2 · Paused · at KOAK"));
    EXPECT_EQ(two["state"].toString(), "paused");
    EXPECT_TRUE(two["canResume"].toBool());
    EXPECT_FALSE(two["canPause"].toBool());

    m->chooseRotationShip();
    r = m->rotation();
    EXPECT_TRUE(r["choosing"].toBool());
    const QVariantList choices = r["choices"].toList();
    ASSERT_EQ(choices.size(), 1);
    EXPECT_EQ(choices[0].toMap()["text"].toString(), "Ship 3 at KSLC");
    int changes = 0;
    QObject::connect(m.get(), &JourneyPageModel::journeyChanged, [&] { ++changes; });
    EXPECT_TRUE(m->assignShip(3));
    EXPECT_EQ(assigned, (std::vector<std::pair<std::int64_t, std::int64_t>>{{7, 3}}));
    EXPECT_FALSE(m->rotation()["choosing"].toBool());
    EXPECT_TRUE(m->resumeShip(2));
    EXPECT_EQ(resumed, (std::vector<std::int64_t>{2}));
    EXPECT_EQ(changes, 2);
    // A refusal shows on the page.
    EXPECT_FALSE(m->pauseShip(1));
    EXPECT_EQ(m->message(), "Ship 1 is already paused.");
    EXPECT_EQ(changes, 2);
}

TEST(JourneyPageModel, RotationOnlyOnACompleteJourney) {
    auto m = pageOf(handMadeFacts(handMadeJourney("Rockies", kRockies, 2, JourneyState::Paused, 2)));
    EXPECT_FALSE(m->rotation()["shown"].toBool());
}

TEST(JourneyPageModel, RotationFull) {
    JourneyPageFacts f = rotationFacts();
    f.rotation->ships.push_back(RotationShip{3, "Ship 3", "KSLC", RotationShipState::Removing});
    f.canJoin.clear();
    auto m = pageOf(f);
    const QVariantMap r = m->rotation();
    EXPECT_EQ(r["shipsText"].toString(), "3 of 3 ships");
    EXPECT_FALSE(r["canAssign"].toBool());
    const QVariantMap leaving = r["ships"].toList()[2].toMap();
    EXPECT_EQ(leaving["text"].toString(), QString::fromUtf8("Ship 3 · Leaving after this leg · at KSLC"));
    EXPECT_FALSE(leaving["canPause"].toBool());
    EXPECT_FALSE(leaving["canRemove"].toBool());
}

TEST(JourneyPageModel, RotationBellyCargo) {
    std::vector<bool> set;
    JourneyPageModel::Actions actions;
    actions.bellyCargo = [&](std::int64_t journey, bool on, std::string*) {
        EXPECT_EQ(journey, 7);
        set.push_back(on);
        return true;
    };
    auto m = pageOf(rotationFacts(), actions);
    EXPECT_TRUE(m->setBellyCargo(false));
    EXPECT_EQ(set, (std::vector<bool>{false}));
}

TEST(JourneyPageModel, RotationDays) {
    JourneyPageFacts f = rotationFacts();
    HistoryDay day;
    day.date = "2026-12-04";
    for (int i = 0; i < 7; ++i) day.legs.push_back(historyLeg("1301", i != 3, 42'000));
    day.onTime = 6;
    day.netCents = 294'000;
    HistoryDay loss;
    loss.date = "2026-12-03";
    loss.legs = {historyLeg("1302", true, -50'000)};
    loss.onTime = 1;
    loss.netCents = -50'000;
    f.history = {day, loss};
    auto m = pageOf(f);
    const QVariantList days = m->rotation()["days"].toList();
    ASSERT_EQ(days.size(), 2);
    const QVariantMap d = days[0].toMap();
    EXPECT_EQ(d["text"].toString(), "Fri 4 Dec");
    EXPECT_EQ(d["sub"].toString(), QString::fromUtf8("7 legs · 6 on time"));
    EXPECT_EQ(d["money"].toString(), "+$2,940");
    EXPECT_FALSE(d["negative"].toBool());
    const QVariantList legs = d["legs"].toList();
    ASSERT_EQ(legs.size(), 7);
    EXPECT_EQ(legs[0].toMap()["text"].toString(), QString::fromUtf8("XLY 1301 KSLC–KPHX"));
    EXPECT_FALSE(legs[0].toMap()["late"].toBool());
    EXPECT_TRUE(legs[3].toMap()["late"].toBool());
    EXPECT_EQ(legs[0].toMap()["money"].toString(), "+$420");
    const QVariantMap l = days[1].toMap();
    EXPECT_EQ(l["sub"].toString(), QString::fromUtf8("1 leg · 1 on time"));
    EXPECT_EQ(l["money"].toString(), QString::fromUtf8("−$500"));
    EXPECT_TRUE(l["negative"].toBool());
}

TEST(JourneyPageModel, DeleteRefusedWithRotation) {
    auto withShips = pageOf(rotationFacts());
    EXPECT_FALSE(withShips->canDelete());
    JourneyPageFacts f = rotationFacts();
    f.rotation->ships.clear();
    {
        auto none = pageOf(f);
        EXPECT_TRUE(none->canDelete());
    }
    HistoryDay day;
    day.date = "2026-12-04";
    day.legs = {historyLeg("1301", true, 42'000)};
    f.history = {day};
    auto flown = pageOf(f);
    EXPECT_FALSE(flown->canDelete());
}

TEST(JourneyPageModel, RotationProblemShows) {
    auto m = pageOf(rotationFacts());
    m->setRotationProblem(QStringLiteral("can't read rotations.yaml. Rotations don't fly without it."));
    EXPECT_EQ(m->rotation()["problem"].toString(), "can't read rotations.yaml. Rotations don't fly without it.");
}
