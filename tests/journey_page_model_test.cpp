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

#include <QStringList>
#include <QVariantMap>

#include <gtest/gtest.h>

#include "geo.h"
#include "journey_page.h"
#include "journey_page_model.h"
#include "journey_store.h"
#include "money.h"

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

