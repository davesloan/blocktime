// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Edit legs (milestone 19b, D-307, D-312): locked legs (flown, or the planned one) stay as they are, the rest are
// rewritten and renumbered in flying order, in one transaction; history is never touched.

#include <format>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "flight_draft.h"
#include "journey_draft.h"
#include "journey_store.h"
#include "planned_flight.h"
#include "ship_name.h"
#include "test_airline.h"

using namespace blocktime;

namespace {

class JourneyEdit : public ::testing::Test {
protected:
    void SetUp() override {
        test::setUpTestAirline(db_);
        test::addJourneyAirports(db_);
    }

    std::int64_t create(const NewJourney& j) {
        std::string error;
        const auto id = createJourney(db_, j, &error);
        EXPECT_TRUE(id.has_value()) << error;
        return id.value_or(0);
    }

    // Nine legs from KBOS, none connecting: CYYR, BIKF, EIDW, LFPG, EIDW, BIKF, CYYR, KSLC, KBOS. From 1200.
    static NewJourney nine() {
        NewJourney j;
        j.name = "Nine";
        j.layoutName = "737-800 Premium";
        j.startIcao = "KBOS";
        j.firstFlightNumber = 1200;
        for (const char* to : {"CYYR", "BIKF", "EIDW", "LFPG", "EIDW", "BIKF", "CYYR", "KSLC", "KBOS"}) {
            j.legs.push_back({to, false});
        }
        j.createdAt = "2026-12-01T10:00:00Z";
        return j;
    }

    // KBOS–CYYR–BIKF–EIDW–BIKF–CYYR–KBOS, legs 2, 3, 5 and 6 connecting, from 1200 skipping 3 and 9.
    static NewJourney six() {
        NewJourney j;
        j.name = "Six";
        j.layoutName = "737-800 Premium";
        j.startIcao = "KBOS";
        j.firstFlightNumber = 1200;
        j.skip.set(3);
        j.skip.set(9);
        j.legs = {{"CYYR", false}, {"BIKF", true}, {"EIDW", true}, {"BIKF", false}, {"CYYR", true}, {"KBOS", true}};
        j.createdAt = "2026-12-01T10:00:00Z";
        return j;
    }

    JourneyDraft draftOf(std::int64_t id) {
        const auto j = loadJourney(db_, id);
        EXPECT_TRUE(j.has_value());
        JourneyDraft d;
        d.name = j->name;
        d.layoutName = j->layoutName;
        d.startIcao = j->startIcao;
        d.firstFlightNumber = j->firstFlightNumber;
        d.skip = j->skip;
        for (const JourneyLegView& l : j->legs) d.legs.push_back({l.destinationIcao, l.connecting, l.id});
        return d;
    }

    // Flies leg `index` with Ship 2: a flight linked to it, block in on day `day`, the ship at its destination.
    void fly(std::int64_t journey, std::size_t index, int day) {
        const auto j = loadJourney(db_, journey);
        const JourneyLegView& leg = j->legs.at(index);
        const std::int64_t f = test::insertFlownFlight(db_, test::k738Ship, leg.originIcao, leg.destinationIcao,
                                                       std::format("2026-12-{:02}T12:00:00Z", day), leg.flightNumber);
        ASSERT_TRUE(db_.exec(std::format("INSERT INTO journey_leg_flight VALUES ({}, {})", leg.id, f)));
        moveShip(test::k738Ship, leg.destinationIcao);
    }

    void moveShip(std::int64_t ship, const std::string& icao) {
        ASSERT_TRUE(db_.exec(std::format("UPDATE airplane SET location_airport_id = (SELECT airport_id FROM airport"
                                         " WHERE icao_code = '{}') WHERE airplane_id = {}", icao, ship)));
    }

    void start(std::int64_t journey, std::int64_t ship) {
        std::string error;
        ASSERT_TRUE(startJourney(db_, journey, ship, &error)) << error;
    }

    // Everything a refused edit must leave as it was.
    std::string dump() {
        std::string out;
        db::Statement q(db_, "SELECT j.name, j.layout_id, j.start_airport_id, j.first_flight_number,"
                             " l.journey_leg_id, l.seq, l.destination_airport_id, l.connecting, l.flight_number"
                             " FROM journey j JOIN journey_leg l USING (journey_id) ORDER BY l.journey_leg_id");
        while (q.next()) {
            for (int c = 0; c < 9; ++c) out += q.text(c) + "|";
            out += "\n";
        }
        return out + history();
    }

    std::string history() {
        std::string out;
        db::Statement q(db_, "SELECT jf.journey_leg_id, f.flight_id, f.flight_number, f.block_in_at FROM flight f"
                             " LEFT JOIN journey_leg_flight jf USING (flight_id) ORDER BY f.flight_id");
        while (q.next()) out += q.text(0) + "|" + q.text(1) + "|" + q.text(2) + "|" + q.text(3) + "\n";
        return out;
    }

    std::string refusal(std::int64_t journey, const JourneyDraft& d) {
        std::string error;
        EXPECT_FALSE(updateJourney(db_, journey, d, &error, "XLY"));
        return error;
    }

    void update(std::int64_t journey, const JourneyDraft& d) {
        std::string error;
        EXPECT_TRUE(updateJourney(db_, journey, d, &error, "XLY")) << error;
    }

    db::Database db_ = db::Database::openInMemory();
};

}  // namespace

TEST_F(JourneyEdit, PlannedChangesEverything) {
    const std::int64_t id = create(six());
    JourneyDraft d;
    d.name = "Mountain Loop";
    d.layoutName = "737-800 Economy";
    d.startIcao = "KSAN";
    d.firstFlightNumber = 3000;
    d.skip.set(5);
    d.legs = {{"KSLC", false, {}}, {"KABQ", false, {}}, {"KSLC", false, {}}, {"KBOS", false, {}}, {"KSAN", false, {}}};
    update(id, d);
    const auto j = loadJourney(db_, id);
    EXPECT_EQ(j->name, "Mountain Loop");
    EXPECT_EQ(j->layoutName, "737-800 Economy");
    EXPECT_EQ(j->startIcao, "KSAN");
    EXPECT_EQ(j->firstFlightNumber, 3000);
    EXPECT_TRUE(j->skip.test(5));
    EXPECT_EQ(j->skip.count(), 1u);
    ASSERT_EQ(j->legs.size(), 5u);
    std::vector<double> courses;
    for (std::size_t i = 0; i < 5; ++i) {
        EXPECT_EQ(j->legs[i].seq, static_cast<int>(i) + 1);
        EXPECT_EQ(j->legs[i].destinationIcao, d.legs[i].destinationIcao);
        courses.push_back(j->legs[i].courseDeg);
    }
    const auto numbers = assignFlightNumbers(3000, d.skip, courses, 0, 0, nullptr);
    for (std::size_t i = 0; i < 5; ++i) EXPECT_EQ(j->legs[i].flightNumber, std::to_string((*numbers)[i]));
}

// Review Focus 1.
TEST_F(JourneyEdit, MidLoopRenumbersInFlyingOrder) {
    const std::int64_t id = create(nine());
    moveShip(test::k738Ship, "EIDW");
    start(id, test::k738Ship);
    ASSERT_EQ(loadJourney(db_, id)->nextLeg, std::optional<std::size_t>(3));
    fly(id, 3, 2);
    fly(id, 4, 3);
    fly(id, 5, 4);
    const auto before = loadJourney(db_, id);
    const std::string historyBefore = history();
    JourneyDraft d = draftOf(id);
    d.legs[7].destinationIcao = "KABQ";  // CYYR–KABQ, then KABQ–KBOS
    update(id, d);
    const auto j = loadJourney(db_, id);
    ASSERT_EQ(j->legs.size(), 9u);
    for (std::size_t i = 3; i <= 5; ++i) {
        EXPECT_EQ(j->legs[i].id, before->legs[i].id);
        EXPECT_EQ(j->legs[i].flightNumber, before->legs[i].flightNumber);
    }
    EXPECT_EQ(j->legs[7].destinationIcao, "KABQ");
    int previous = std::stoi(j->legs[5].flightNumber);
    for (const std::size_t i : {6u, 7u, 8u, 0u, 1u, 2u}) {
        const int number = std::stoi(j->legs[i].flightNumber);
        EXPECT_GT(number, previous) << "leg " << i + 1;
        previous = number;
    }
    EXPECT_EQ(history(), historyBefore);
    EXPECT_EQ(j->state, JourneyState::Flying);
    EXPECT_EQ(j->nextLeg, std::optional<std::size_t>(6));
}

TEST_F(JourneyEdit, AddAndRemoveShiftsLockedSeq) {
    const std::int64_t id = create(six());
    start(id, test::leaseShipAt(db_, "737-800 Premium", "KBOS"));
    const auto j0 = loadJourney(db_, id);
    const std::int64_t ship = *j0->airplaneId;
    for (std::size_t i = 0; i < 2; ++i) {
        const JourneyLegView& leg = j0->legs[i];
        const std::int64_t f = test::insertFlownFlight(db_, ship, leg.originIcao, leg.destinationIcao,
                                                       std::format("2026-12-0{}T12:00:00Z", i + 2), leg.flightNumber);
        ASSERT_TRUE(db_.exec(std::format("INSERT INTO journey_leg_flight VALUES ({}, {})", leg.id, f)));
    }
    const std::string historyBefore = history();
    JourneyDraft d = draftOf(id);
    // Insert EIDW–LFPG after leg 3, so old leg 4 flies LFPG–BIKF; remove old leg 5 (BIKF–CYYR).
    d.legs.insert(d.legs.begin() + 3, JourneyDraft::Leg{"LFPG", false, {}});
    d.legs[4].connecting = false;
    d.legs.erase(d.legs.begin() + 5);
    update(id, d);
    const auto j = loadJourney(db_, id);
    ASSERT_EQ(j->legs.size(), 6u);
    for (std::size_t i = 0; i < 6; ++i) EXPECT_EQ(j->legs[i].seq, static_cast<int>(i) + 1);
    EXPECT_EQ(j->legs[0].id, j0->legs[0].id);
    EXPECT_EQ(j->legs[1].id, j0->legs[1].id);
    EXPECT_TRUE(j->legs[0].flightId.has_value());
    EXPECT_TRUE(j->legs[1].flightId.has_value());
    EXPECT_EQ(j->legs[3].originIcao, "EIDW");
    EXPECT_EQ(j->legs[3].destinationIcao, "LFPG");
    EXPECT_EQ(j->legs[5].originIcao, "BIKF");
    EXPECT_EQ(j->legs[5].destinationIcao, "KBOS");
    EXPECT_EQ(history(), historyBefore);
}

// Review Focus 2.
TEST_F(JourneyEdit, LockedLegKeepsItsOrigin) {
    const std::int64_t id = create(nine());
    moveShip(test::k738Ship, "EIDW");
    start(id, test::k738Ship);
    fly(id, 3, 2);
    fly(id, 4, 3);
    const std::string before = dump();
    JourneyDraft d = draftOf(id);
    d.legs[2].destinationIcao = "LFPG";
    EXPECT_EQ(refusal(id, d), "Leg 4 was flown from EIDW, so leg 3 must end there.");
    EXPECT_EQ(dump(), before);
}

TEST_F(JourneyEdit, PlannedLegLocked) {
    const std::int64_t id = test::createTestJourney(db_);  // KBFI–KSAN–KBFI–KSAN–KBFI, leg 2 connecting
    start(id, test::k738Ship);
    fly(id, 0, 2);
    fly(id, 1, 3);
    std::string error;
    const FlightAirplane a = *loadFlightAirplane(db_, test::k738Ship);
    const auto leg = nextLegPlan(db_, a, &error);
    ASSERT_TRUE(leg.has_value()) << error;
    const FlightDraft fd = FlightDraft::forJourneyLeg(a, Rates{}, *leg, checkDestination(db_, a, leg->destinationIcao));
    ASSERT_TRUE(createPlannedFlight(db_, fd.toNew("2026-12-04T10:00:00Z", {}), &error).has_value()) << error;
    const std::string number = loadJourney(db_, id)->legs[2].flightNumber;
    ASSERT_TRUE(loadJourney(db_, id)->legs[2].planned);
    const std::string before = dump();
    JourneyDraft d = draftOf(id);
    d.legs.erase(d.legs.begin() + 2);
    EXPECT_EQ(refusal(id, d), "Leg 3 is planned (XLY " + number + "); it can't change.");
    d = draftOf(id);
    d.legs[2].destinationIcao = "KSLC";
    EXPECT_EQ(refusal(id, d), "Leg 3 is planned (XLY " + number + "); it can't change.");
    EXPECT_EQ(dump(), before);
}

TEST_F(JourneyEdit, FixedOnceLocked) {
    const std::int64_t id = create(six());
    start(id, test::leaseShipAt(db_, "737-800 Premium", "KBOS"));
    const auto j = loadJourney(db_, id);
    const std::int64_t f = test::insertFlownFlight(db_, *j->airplaneId, "KBOS", "CYYR", "2026-12-02T12:00:00Z",
                                                   j->legs[0].flightNumber);
    ASSERT_TRUE(db_.exec(std::format("INSERT INTO journey_leg_flight VALUES ({}, {})", j->legs[0].id, f)));
    const std::string before = dump();
    JourneyDraft d = draftOf(id);
    d.firstFlightNumber = 1300;
    EXPECT_EQ(refusal(id, d), "The starting number can't change once a leg is flown.");
    d = draftOf(id);
    d.layoutName = "737-800 Economy";
    EXPECT_EQ(refusal(id, d), "The layout can't change once a leg is flown.");
    d = draftOf(id);
    d.startIcao = "CYYR";
    EXPECT_EQ(refusal(id, d), "The start can't change once a leg is flown.");
    d = draftOf(id);
    d.skip.reset(3);
    EXPECT_EQ(refusal(id, d), "The skipped digits can't change once a leg is flown.");
    d = draftOf(id);
    d.name = "Renamed";
    update(id, d);
    EXPECT_EQ(loadJourney(db_, id)->name, "Renamed");
    EXPECT_NE(dump(), before);
}

TEST_F(JourneyEdit, ShipNeedsALegToStart) {
    const std::int64_t id = create(six());
    const std::int64_t ship = test::leaseShipAt(db_, "737-800 Premium", "KBOS");
    start(id, ship);
    const std::string before = dump();
    JourneyDraft d = draftOf(id);
    d.startIcao = "BIKF";
    d.legs = {{"EIDW", false, {}}, {"BIKF", false, {}}, {"CYYR", false, {}},
              {"KBOS", true, {}},  {"CYYR", true, {}},  {"BIKF", true, {}}};
    EXPECT_EQ(refusal(id, d), shipLabel(ship) + " is at KBOS: keep a leg from KBOS that isn't connecting.");
    d = draftOf(id);
    d.layoutName = "737-800 Economy";
    EXPECT_EQ(refusal(id, d), "The layout can't change while " + shipLabel(ship) + " is on the journey.");
    EXPECT_EQ(dump(), before);
}

TEST_F(JourneyEdit, RulesStillApply) {
    const std::int64_t id = create(six());
    const std::string before = dump();
    JourneyDraft d = draftOf(id);
    d.legs = {{"CYYR", false, {}}, {"BIKF", true, {}}, {"KBOS", false, {}}};
    EXPECT_EQ(refusal(id, d), "A journey needs at least 4 legs.");
    EXPECT_EQ(dump(), before);
}

// Review: legs added after a start that wrapped past leg 1 would split the flown legs into two runs, leaving the ship
// at the end of one with the next leg starting elsewhere.
TEST_F(JourneyEdit, LockedLegsStayOneRun) {
    const std::int64_t id = create(nine());
    moveShip(test::k738Ship, "KSLC");
    start(id, test::k738Ship);
    fly(id, 8, 2);  // leg 9, KSLC–KBOS
    fly(id, 0, 3);  // leg 1, KBOS–CYYR
    const std::string before = dump();
    JourneyDraft d = draftOf(id);
    d.legs.push_back({"CYYR", false, {}});
    d.legs.push_back({"KBOS", false, {}});
    EXPECT_EQ(refusal(id, d), "New legs can't go between flown legs: keep them one after another.");
    EXPECT_EQ(dump(), before);
}

// Review: after a start that wrapped past leg 1, the legs still to fly are numbered above every flown number, so a
// changed course can't land on a flown leg's number.
TEST_F(JourneyEdit, NumbersAboveEveryLockedNumber) {
    const std::int64_t id = create(nine());
    moveShip(test::k738Ship, "KSLC");
    start(id, test::k738Ship);
    fly(id, 8, 2);  // leg 9
    fly(id, 0, 3);  // leg 1
    const auto before = loadJourney(db_, id);
    const int highest = std::max(std::stoi(before->legs[8].flightNumber), std::stoi(before->legs[0].flightNumber));
    JourneyDraft d = draftOf(id);
    d.legs[6].destinationIcao = "EIDW";  // BIKF–EIDW, then EIDW–KSLC
    update(id, d);
    const auto j = loadJourney(db_, id);
    EXPECT_EQ(j->legs[8].flightNumber, before->legs[8].flightNumber);
    EXPECT_EQ(j->legs[0].flightNumber, before->legs[0].flightNumber);
    int previous = highest;
    for (std::size_t i = 1; i <= 7; ++i) {
        const int number = std::stoi(j->legs[i].flightNumber);
        EXPECT_GT(number, previous) << "leg " << i + 1;
        previous = number;
    }
}
