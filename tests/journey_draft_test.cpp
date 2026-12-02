// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Checking a draft journey (milestone 19b, D-307, D-312): the per-leg preview, the rules, the numbers and the
// refusals that New Journey, createJourney and updateJourney share.

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "catalog.h"
#include "journey_draft.h"
#include "journey_rules.h"
#include "journey_store.h"
#include "ship_name.h"
#include "test_airline.h"

using namespace blocktime;

namespace {

bool endsWith(const std::string& s, const std::string& tail) {
    return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

// The test airline with the journey airports; the 737-800 Premium profile's minimum runway is 6,500 ft, and the
// catalog's 737-800 range is cut to 2,500 nm so LFPG–OMDB (about 2,820 nm) is past it.
class JourneyDraftTest : public ::testing::Test {
protected:
    void SetUp() override {
        test::setUpTestAirline(db_);
        test::addJourneyAirports(db_);
        ASSERT_TRUE(db_.exec("UPDATE simbrief_profile SET min_runway_ft = 6500 WHERE layout_id ="
                             " (SELECT layout_id FROM layout WHERE name = '737-800 Premium')"));
        catalog_ = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
        for (CatalogType& t : catalog_.types) {
            if (t.code == "737-800") t.maxRangeNm = 2500;
        }
    }

    // The mockup's part-way draft: KBOS, CYYR, BIKF and EIDW connecting, LFPG, OMDB; numbered from 1200.
    static JourneyDraft mockup() {
        JourneyDraft d;
        d.name = "Around the World";
        d.layoutName = "737-800 Premium";
        d.startIcao = "KBOS";
        d.firstFlightNumber = 1200;
        d.legs = {{"CYYR", false, {}}, {"BIKF", true, {}}, {"EIDW", true, {}}, {"LFPG", false, {}}, {"OMDB", false, {}}};
        return d;
    }

    // KBOS–CYYR–BIKF–EIDW–BIKF–CYYR–KBOS, legs 2, 3, 5 and 6 connecting, from 1200 skipping 3 and 9.
    static NewJourney northAtlantic(const std::string& name = "Demo North Atlantic") {
        NewJourney j;
        j.name = name;
        j.layoutName = "737-800 Premium";
        j.startIcao = "KBOS";
        j.firstFlightNumber = 1200;
        j.skip.set(3);
        j.skip.set(9);
        j.legs = {{"CYYR", false}, {"BIKF", true}, {"EIDW", true}, {"BIKF", false}, {"CYYR", true}, {"KBOS", true}};
        j.createdAt = "2026-12-01T10:00:00Z";
        return j;
    }

    std::int64_t create(const NewJourney& j) {
        std::string error;
        const auto id = createJourney(db_, j, &error);
        EXPECT_TRUE(id.has_value()) << error;
        return id.value_or(0);
    }

    // The saved journey as an edit draft: the same legs with their ids.
    JourneyDraft editDraft(std::int64_t id) {
        const auto j = loadJourney(db_, id);
        EXPECT_TRUE(j.has_value());
        JourneyDraft d;
        d.journeyId = id;
        d.name = j->name;
        d.layoutName = j->layoutName;
        d.startIcao = j->startIcao;
        d.firstFlightNumber = j->firstFlightNumber;
        d.skip = j->skip;
        for (const JourneyLegView& l : j->legs) d.legs.push_back({l.destinationIcao, l.connecting, l.id});
        return d;
    }

    void flyLeg(const JourneyLegView& leg, const std::string& blockIn) {
        const std::int64_t f = test::insertFlownFlight(db_, test::k738Ship, leg.originIcao, leg.destinationIcao,
                                                       blockIn, leg.flightNumber);
        ASSERT_TRUE(db_.exec("INSERT INTO journey_leg_flight VALUES (" + std::to_string(leg.id) + ", " +
                             std::to_string(f) + ")"));
    }

    db::Database db_ = db::Database::openInMemory();
    Catalog catalog_;
};

}  // namespace

TEST_F(JourneyDraftTest, MockupPartway) {
    const DraftCheck c = checkDraft(db_, &catalog_, mockup());
    ASSERT_EQ(c.legs.size(), 5u);
    EXPECT_EQ(c.legs[0].originIcao, "KBOS");
    EXPECT_EQ(c.legs[1].originIcao, "CYYR");
    EXPECT_EQ(c.legs[1].destinationIcao, "BIKF");
    EXPECT_EQ(c.legs[0].destinationName, "Goose Bay");
    EXPECT_TRUE(c.rules.enoughLegs);
    EXPECT_TRUE(c.rules.farEnough);
    EXPECT_FALSE(c.rules.closesLoop);
    EXPECT_TRUE(c.rules.firstNotConnecting);
    EXPECT_TRUE(endsWith(c.legs[4].warning, " nm, past the layout's range")) << c.legs[4].warning;
    EXPECT_EQ(c.legs[4].warning.substr(0, 2), "2,") << c.legs[4].warning;
    for (std::size_t i = 0; i < 4; ++i) EXPECT_EQ(c.legs[i].warning, "") << i;
    for (const DraftLeg& l : c.legs) {
        EXPECT_TRUE(l.known);
        EXPECT_GT(l.distanceNm, 0);
        EXPECT_NE(l.flightNumber, "");
        EXPECT_FALSE(l.locked);
    }
    EXPECT_EQ(c.legs[0].flightNumber, "1201");
    EXPECT_TRUE(c.refusals.empty());
    EXPECT_FALSE(c.ok());
}

TEST_F(JourneyDraftTest, ShortRunwayWarns) {
    JourneyDraft d = mockup();
    d.legs[3].destinationIcao = "KXSR";
    DraftCheck c = checkDraft(db_, &catalog_, d);
    EXPECT_EQ(c.legs[3].warning, "Longest runway 4,000 ft, under the layout's 6,500");
    d.layoutName = "737-800 Economy";  // no SimBrief profile read yet
    c = checkDraft(db_, &catalog_, d);
    EXPECT_EQ(c.legs[3].warning, "");
}

TEST_F(JourneyDraftTest, UnknownAirportStopsNumbers) {
    JourneyDraft d = mockup();
    d.legs = {{"CYYR", false, {}}, {"ZZZZ", false, {}}, {"EIDW", false, {}}};
    const DraftCheck c = checkDraft(db_, &catalog_, d);
    ASSERT_EQ(c.legs.size(), 3u);
    EXPECT_TRUE(c.legs[0].known);
    EXPECT_FALSE(c.legs[1].known);
    EXPECT_EQ(c.legs[1].warning, "Not in the airport data");
    EXPECT_EQ(c.legs[1].distanceNm, 0);
    EXPECT_EQ(c.legs[1].destinationName, "");
    EXPECT_FALSE(c.legs[2].known) << "its origin isn't known";
    EXPECT_EQ(c.legs[2].destinationName, "Dublin");
    EXPECT_EQ(c.legs[2].warning, "");
    EXPECT_EQ(c.legs[0].flightNumber, "1201");
    EXPECT_EQ(c.legs[1].flightNumber, "");
    EXPECT_EQ(c.legs[2].flightNumber, "");
    EXPECT_NEAR(c.rules.totalNm, c.legs[0].distanceNm, 1e-9) << "unknown legs add nothing";
    EXPECT_FALSE(c.ok());
    EXPECT_EQ(draftRefusal(c, d), "ZZZZ isn't in the airport data.");
}

TEST_F(JourneyDraftTest, NameRefusals) {
    JourneyDraft d = mockup();
    d.name = "  ";
    EXPECT_EQ(checkDraft(db_, &catalog_, d).refusals, std::vector<std::string>{"Give the journey a name."});
    const std::int64_t id = create(northAtlantic());
    d = mockup();
    d.name = "demo north atlantic";
    d.firstFlightNumber = 3000;
    EXPECT_EQ(checkDraft(db_, &catalog_, d).refusals,
              std::vector<std::string>{"There's already a journey called Demo North Atlantic."});
    JourneyDraft self = editDraft(id);
    EXPECT_TRUE(checkDraft(db_, &catalog_, self).refusals.empty());
    self.name = "DEMO NORTH ATLANTIC";
    EXPECT_TRUE(checkDraft(db_, &catalog_, self).refusals.empty()) << "its own name, in other capitals";
}

TEST_F(JourneyDraftTest, NumberClashRefused) {
    const std::int64_t ship = test::leaseShipAt(db_, "737-800 Premium", "KBOS", "1201");
    const DraftCheck c = checkDraft(db_, &catalog_, mockup());
    ASSERT_EQ(c.refusals.size(), 1u);
    EXPECT_EQ(c.refusals[0], "Leg 1's flight number 1201 is " + shipLabel(ship) + "'s flight number.");
}

TEST_F(JourneyDraftTest, EditIgnoresOwnUnlockedNumbers) {
    const std::int64_t id = create(northAtlantic());
    const auto before = loadJourney(db_, id);
    const DraftCheck c = checkDraft(db_, &catalog_, editDraft(id));
    EXPECT_TRUE(c.refusals.empty()) << c.refusals.front();
    EXPECT_TRUE(c.ok());
    ASSERT_EQ(c.legs.size(), 6u);
    for (std::size_t i = 0; i < 6; ++i) {
        EXPECT_EQ(c.legs[i].flightNumber, before->legs[i].flightNumber) << i;
        EXPECT_FALSE(c.legs[i].locked);
    }
}

TEST_F(JourneyDraftTest, EditNumbersFromLockedRun) {
    const std::int64_t id = create(northAtlantic());
    const auto before = loadJourney(db_, id);
    flyLeg(before->legs[0], "2026-12-01T12:00:00Z");
    flyLeg(before->legs[1], "2026-12-01T16:00:00Z");
    JourneyDraft d = editDraft(id);
    d.legs[2].destinationIcao = "LFPG";  // BIKF–LFPG, then LFPG–BIKF
    const DraftCheck c = checkDraft(db_, &catalog_, d);
    ASSERT_EQ(c.legs.size(), 6u);
    EXPECT_TRUE(c.refusals.empty()) << c.refusals.front();
    EXPECT_TRUE(c.legs[0].locked);
    EXPECT_TRUE(c.legs[1].locked);
    EXPECT_EQ(c.legs[0].flightNumber, before->legs[0].flightNumber);
    EXPECT_EQ(c.legs[1].flightNumber, before->legs[1].flightNumber);
    std::vector<double> courses{c.legs[1].courseDeg};
    for (std::size_t i = 2; i < 6; ++i) {
        EXPECT_FALSE(c.legs[i].locked);
        courses.push_back(c.legs[i].courseDeg);
    }
    const auto numbers = assignFlightNumbers(1200, d.skip, courses, 1, std::stoi(before->legs[1].flightNumber), nullptr);
    ASSERT_TRUE(numbers.has_value());
    for (std::size_t i = 0; i < 4; ++i) EXPECT_EQ(c.legs[i + 2].flightNumber, std::to_string((*numbers)[i])) << i;
}
