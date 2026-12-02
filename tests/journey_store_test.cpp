// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <map>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "flight_draft.h"
#include "journey_rules.h"
#include "journey_store.h"
#include "leasing.h"
#include "planned_flight.h"
#include "test_airline.h"

using namespace blocktime;

namespace {

// The test airline with the journey airports and two more 737-800 Premium ships: Ship 3 at KBOS, Ship 4 at BIKF.
class JourneyStoreTest : public ::testing::Test {
protected:
    void SetUp() override {
        test::setUpTestAirline(db_);
        test::addJourneyAirports(db_);
        bos_ = test::leaseShipAt(db_, "737-800 Premium", "KBOS");
        kef_ = test::leaseShipAt(db_, "737-800 Premium", "BIKF");
        ASSERT_EQ(bos_, 3);
        ASSERT_EQ(kef_, 4);
    }

    // KBOS–CYYR–BIKF–EIDW–BIKF–CYYR–KBOS, legs 2, 3, 5 and 6 connecting, numbered from 1200 skipping 3 and 9.
    NewJourney northAtlantic(const std::string& name = "Around the World") {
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

    // KSAN–KSLC–KABQ–KSLC–KBOS–KSAN, no connecting legs.
    NewJourney west() {
        NewJourney j;
        j.name = "Mountain Loop";
        j.layoutName = "737-800 Premium";
        j.startIcao = "KSAN";
        j.firstFlightNumber = 2000;
        j.legs = {{"KSLC", false}, {"KABQ", false}, {"KSLC", false}, {"KBOS", false}, {"KSAN", false}};
        j.createdAt = "2026-12-01T10:00:00Z";
        return j;
    }

    std::int64_t create(const NewJourney& j) {
        std::string error;
        const auto id = createJourney(db_, j, &error);
        EXPECT_TRUE(id.has_value()) << error;
        return id.value_or(0);
    }

    void moveShip(std::int64_t ship, const std::string& icao) {
        ASSERT_TRUE(db_.exec("UPDATE airplane SET location_airport_id = (SELECT airport_id FROM airport WHERE icao_code"
                             " = '" + icao + "') WHERE airplane_id = " + std::to_string(ship)));
    }

    void link(std::int64_t legId, std::int64_t flightId) {
        ASSERT_TRUE(db_.exec("INSERT INTO journey_leg_flight VALUES (" + std::to_string(legId) + ", " +
                             std::to_string(flightId) + ")"));
    }

    // Flies leg `index` of the journey with `ship`: a flight row linked to it, the ship parked at its destination.
    void fly(const JourneyView& j, std::size_t index, std::int64_t ship, const std::string& blockIn, int cargo = 0) {
        const JourneyLegView& leg = j.legs.at(index);
        link(leg.id, test::insertFlownFlight(db_, ship, leg.originIcao, leg.destinationIcao, blockIn,
                                             leg.flightNumber, cargo));
        moveShip(ship, leg.destinationIcao);
    }

    int count(const std::string& sql) {
        db::Statement q(db_, sql);
        EXPECT_TRUE(q.next()) << sql;
        return static_cast<int>(q.integer(0));
    }

    // A free flight for `ship` from where it is, numbered `number`.
    std::optional<std::int64_t> planFree(std::int64_t ship, const std::string& number, std::string* error) {
        const auto airplane = loadFlightAirplane(db_, ship);
        EXPECT_TRUE(airplane.has_value());
        NewPlannedFlight f;
        f.airplaneId = ship;
        f.originIcao = airplane->originIcao;
        f.destinationIcao = airplane->originIcao == "KSAN" ? "KBFI" : "KSAN";
        f.flightNumber = number;
        f.kind = FlightKind::Passenger;
        f.cabins = {{"economy", 100}};
        f.fuelPriceCentsPer100Lb = 4100;
        f.plannedAt = "2026-12-01T12:00:00Z";
        return createPlannedFlight(db_, f, error);
    }

    db::Database db_ = db::Database::openInMemory();
    std::int64_t bos_ = 0, kef_ = 0;
};

}  // namespace

TEST_F(JourneyStoreTest, CreateAndRead) {
    const std::int64_t id = create(northAtlantic());
    const auto j = loadJourney(db_, id);
    ASSERT_TRUE(j.has_value());
    EXPECT_EQ(j->name, "Around the World");
    EXPECT_EQ(j->layoutName, "737-800 Premium");
    EXPECT_EQ(j->typeCode, "737-800");
    EXPECT_EQ(j->family, "737");
    EXPECT_EQ(j->startIcao, "KBOS");
    EXPECT_EQ(j->startName, "Boston Logan");
    EXPECT_EQ(j->firstFlightNumber, 1200);
    EXPECT_TRUE(j->skip.test(3) && j->skip.test(9));
    EXPECT_EQ(j->skip.count(), 2u);
    ASSERT_EQ(j->legs.size(), 6u);
    const std::vector<std::string> origins{"KBOS", "CYYR", "BIKF", "EIDW", "BIKF", "CYYR"};
    const std::vector<std::string> dests{"CYYR", "BIKF", "EIDW", "BIKF", "CYYR", "KBOS"};
    const std::vector<bool> connecting{false, true, true, false, true, true};
    std::vector<double> courses;
    for (std::size_t i = 0; i < 6; ++i) {
        EXPECT_EQ(j->legs[i].seq, static_cast<int>(i) + 1);
        EXPECT_EQ(j->legs[i].originIcao, origins[i]);
        EXPECT_EQ(j->legs[i].destinationIcao, dests[i]);
        EXPECT_EQ(j->legs[i].connecting, connecting[i]) << i;
        EXPECT_FALSE(j->legs[i].flightId.has_value());
        EXPECT_FALSE(j->legs[i].planned);
        courses.push_back(j->legs[i].courseDeg);
    }
    EXPECT_EQ(j->legs[0].destinationName, "Goose Bay");
    const auto numbers = assignFlightNumbers(1200, j->skip, courses, 0, 0, nullptr);
    ASSERT_TRUE(numbers.has_value());
    for (std::size_t i = 0; i < 6; ++i) EXPECT_EQ(j->legs[i].flightNumber, std::to_string((*numbers)[i]));
    EXPECT_EQ(j->legs[0].flightNumber, "1201");  // north-east
    EXPECT_EQ(j->state, JourneyState::Planned);
    EXPECT_FALSE(j->nextLeg.has_value());
    EXPECT_FALSE(j->airplaneId.has_value());
    EXPECT_EQ(j->legsFlown(), 0);

    std::vector<PlannedLeg> planned;
    const auto at = [&](const std::string& icao) {
        db::Statement q(db_, "SELECT latitude, longitude FROM airport WHERE icao_code = ?");
        q.bind(1, std::string_view(icao));
        EXPECT_TRUE(q.next());
        return std::pair{q.real(0), q.real(1)};
    };
    for (const auto& l : j->legs) {
        const auto [olat, olon] = at(l.originIcao);
        const auto [dlat, dlon] = at(l.destinationIcao);
        planned.push_back({l.originIcao, l.destinationIcao, olat, olon, dlat, dlon, l.connecting});
    }
    EXPECT_NEAR(j->totalNm(), checkJourney("KBOS", planned).totalNm, 1);
    EXPECT_GT(j->totalNm(), 2000);
}

TEST_F(JourneyStoreTest, CreateRefusals) {
    const auto refusal = [&](const NewJourney& j) {
        std::string error;
        EXPECT_FALSE(createJourney(db_, j, &error).has_value()) << j.name;
        return error;
    };
    NewJourney three = northAtlantic();
    three.legs = {{"CYYR", false}, {"BIKF", true}, {"KBOS", false}};
    EXPECT_EQ(refusal(three), "A journey needs at least 4 legs.");

    NewJourney shortLoop = west();
    shortLoop.legs = {{"KSLC", false}, {"KABQ", false}, {"KSLC", false}, {"KSAN", false}};
    EXPECT_EQ(refusal(shortLoop).substr(0, 39), "A journey needs at least 2,000 nm; this");

    NewJourney open = northAtlantic();
    open.legs.pop_back();
    EXPECT_EQ(refusal(open), "The last leg must end at KBOS.");

    NewJourney first = northAtlantic();
    first.legs[0].connecting = true;
    EXPECT_EQ(refusal(first), "Leg 1 can't be connecting.");

    NewJourney unknown = northAtlantic();
    unknown.legs[1].destinationIcao = "ZZZZ";
    EXPECT_EQ(refusal(unknown), "ZZZZ isn't in the airport data.");

    NewJourney blank = northAtlantic("  ");
    EXPECT_EQ(refusal(blank), "Give the journey a name.");

    create(northAtlantic());
    EXPECT_EQ(refusal(northAtlantic()), "There's already a journey called Around the World.");

    NewJourney clash = northAtlantic("Second Atlantic");  // the same numbers
    EXPECT_EQ(refusal(clash), "Leg 1's flight number 1201 is already Around the World's leg 1.");

    ASSERT_TRUE(db_.exec("UPDATE airplane SET free_flight_number = '2001' WHERE airplane_id = 2"));
    EXPECT_EQ(refusal(west()), "Leg 1's flight number 2001 is Ship 2's flight number.");

    EXPECT_EQ(count("SELECT COUNT(*) FROM journey"), 1);
    EXPECT_EQ(count("SELECT COUNT(*) FROM journey_leg"), 6);
}

// D-312: names are compared ignoring case.
TEST_F(JourneyStoreTest, NameTakenIgnoringCase) {
    create(northAtlantic());
    NewJourney lower = northAtlantic("around the world");
    lower.firstFlightNumber = 3000;
    std::string error;
    EXPECT_FALSE(createJourney(db_, lower, &error).has_value());
    EXPECT_EQ(error, "There's already a journey called Around the World.");
}

TEST_F(JourneyStoreTest, StartAtStart) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    const auto j = loadJourney(db_, id);
    ASSERT_TRUE(j.has_value());
    EXPECT_EQ(j->state, JourneyState::Flying);
    EXPECT_EQ(j->airplaneId, bos_);
    ASSERT_TRUE(j->nextLeg.has_value());
    EXPECT_EQ(*j->nextLeg, 0u);
    const auto mine = journeyOfAirplane(db_, bos_);
    ASSERT_TRUE(mine.has_value());
    EXPECT_EQ(mine->id, id);
    EXPECT_FALSE(journeyOfAirplane(db_, kef_).has_value());
}

TEST_F(JourneyStoreTest, StartMidLoopWraps) {
    const std::int64_t id = create(west());
    moveShip(bos_, "KABQ");
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    auto j = loadJourney(db_, id);
    ASSERT_TRUE(j && j->nextLeg);
    EXPECT_EQ(*j->nextLeg, 2u);  // leg 3, KABQ–KSLC
    fly(*j, 2, bos_, "2026-12-02T10:00:00Z");
    j = loadJourney(db_, id);
    EXPECT_EQ(*j->nextLeg, 3u);
    fly(*j, 3, bos_, "2026-12-03T10:00:00Z");
    fly(*j, 4, bos_, "2026-12-04T10:00:00Z");
    j = loadJourney(db_, id);
    ASSERT_TRUE(j->nextLeg.has_value());
    EXPECT_EQ(*j->nextLeg, 0u) << "wraps to leg 1";
    EXPECT_EQ(j->legsFlown(), 3);
    EXPECT_EQ(j->state, JourneyState::Flying);
}

TEST_F(JourneyStoreTest, StartRefusals) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    // Ship 1 (the BBJ2), delivered and parked at KBOS.
    ASSERT_TRUE(db_.exec("UPDATE airplane SET awaiting_delivery = 0, location_airport_id = (SELECT airport_id FROM"
                         " airport WHERE icao_code = 'KBOS') WHERE airplane_id = 1"));
    EXPECT_FALSE(startJourney(db_, id, 1, &error));
    EXPECT_EQ(error, "Ship 1 is a 737-800 BBJ2 VIP; Around the World is flown by 737-800 Premium ships.");

    moveShip(kef_, "CYYR");
    EXPECT_FALSE(startJourney(db_, id, kef_, &error));
    EXPECT_EQ(error, "A journey is joined at the start of a connecting chain: KBOS.");

    moveShip(kef_, "KSAN");
    EXPECT_FALSE(startJourney(db_, id, kef_, &error));
    EXPECT_EQ(error, "Ship 4 is at KSAN; Around the World can start at KBOS or EIDW.");

    std::string planError;
    ASSERT_TRUE(planFree(bos_, "77", &planError).has_value()) << planError;
    EXPECT_FALSE(startJourney(db_, id, bos_, &error));
    EXPECT_EQ(error, "Ship 3 has a flight planned. Settle or cancel it first.");
    ASSERT_TRUE(cancelPlannedFlight(db_, &planError)) << planError;

    const std::int64_t other = create(west());
    ASSERT_TRUE(startJourney(db_, other, kef_, &error)) << error;  // Ship 4 is at KSAN
    moveShip(kef_, "KBOS");
    EXPECT_FALSE(startJourney(db_, id, kef_, &error));
    EXPECT_EQ(error, "Ship 4 is on the journey Mountain Loop.");

    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    const std::int64_t third = test::leaseShipAt(db_, "737-800 Premium", "KBOS");
    EXPECT_FALSE(startJourney(db_, id, third, &error));
    EXPECT_EQ(error, "Around the World is already flying with Ship 3.");
}

TEST_F(JourneyStoreTest, PauseAndResume) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    auto j = loadJourney(db_, id);
    fly(*j, 0, bos_, "2026-12-02T10:00:00Z");  // KBOS → CYYR
    fly(*j, 1, bos_, "2026-12-03T10:00:00Z");  // CYYR → BIKF
    ASSERT_TRUE(pauseJourney(db_, id, &error)) << error;
    j = loadJourney(db_, id);
    EXPECT_EQ(j->state, JourneyState::Paused);
    EXPECT_FALSE(j->airplaneId.has_value());
    EXPECT_FALSE(journeyOfAirplane(db_, bos_).has_value());
    ASSERT_TRUE(j->nextLeg.has_value());
    EXPECT_EQ(*j->nextLeg, 2u) << "a paused journey still knows its next leg";

    EXPECT_FALSE(resumeJourney(db_, id, test::k738Ship, &error));
    EXPECT_EQ(error, "Ship 2 is at KBFI; Around the World goes on from BIKF.");
    EXPECT_EQ(shipsThatCanFly(db_, *j), (std::vector<std::int64_t>{bos_, kef_}));

    ASSERT_TRUE(resumeJourney(db_, id, kef_, &error)) << error;
    j = loadJourney(db_, id);
    EXPECT_EQ(j->state, JourneyState::Flying);
    EXPECT_EQ(j->airplaneId, kef_);
    EXPECT_EQ(*j->nextLeg, 2u);
}

TEST_F(JourneyStoreTest, ShipsThatCanStart) {
    const std::int64_t id = create(northAtlantic());
    moveShip(test::k738Ship, "EIDW");
    const auto j = loadJourney(db_, id);
    EXPECT_EQ(shipsThatCanFly(db_, *j), (std::vector<std::int64_t>{test::k738Ship, bos_}))
        << "KBOS and EIDW start chains; BIKF doesn't";
}

TEST_F(JourneyStoreTest, PauseRefusedWhileLegPlanned) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    const auto j = loadJourney(db_, id);
    ASSERT_TRUE(db_.exec("INSERT INTO planned_flight (planned_flight_id, airplane_id, origin_airport_id,"
                         " destination_airport_id, flight_number, kind, cargo_lb, fuel_price_cents_per_100lb,"
                         " planned_at) SELECT 1, 3, o.airport_id, d.airport_id, '1201', 'passenger', 0, 4100,"
                         " '2026-12-01T12:00:00Z' FROM airport o, airport d WHERE o.icao_code = 'KBOS' AND"
                         " d.icao_code = 'CYYR';"
                         "INSERT INTO planned_flight_journey_leg VALUES (1, " + std::to_string(j->legs[0].id) + ")"));
    EXPECT_TRUE(loadJourney(db_, id)->legs[0].planned);
    EXPECT_FALSE(pauseJourney(db_, id, &error, "XLY"));
    EXPECT_EQ(error, "Cancel the planned flight XLY 1201 first.");
    EXPECT_EQ(loadJourney(db_, id)->state, JourneyState::Flying);
}

TEST_F(JourneyStoreTest, DeleteKeepsFlightsAndShip) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    fly(*loadJourney(db_, id), 0, bos_, "2026-12-02T10:00:00Z");
    ASSERT_TRUE(deleteJourney(db_, id, &error)) << error;
    EXPECT_FALSE(loadJourney(db_, id).has_value());
    EXPECT_EQ(count("SELECT COUNT(*) FROM flight"), 1);
    EXPECT_EQ(count("SELECT COUNT(*) FROM journey_leg"), 0);
    EXPECT_EQ(count("SELECT COUNT(*) FROM airplane a JOIN airport p ON p.airport_id = a.location_airport_id"
                    " WHERE a.airplane_id = 3 AND p.icao_code = 'CYYR'"),
              1);
    EXPECT_FALSE(journeyOfAirplane(db_, bos_).has_value());
    EXPECT_TRUE(journeyNumberClash(db_, "1201").empty()) << "a deleted journey frees its numbers";
}

TEST_F(JourneyStoreTest, DeleteRefusedWhileLegPlanned) {
    const std::int64_t id = create(west());
    ASSERT_TRUE(db_.exec("INSERT INTO planned_flight (planned_flight_id, airplane_id, origin_airport_id,"
                         " destination_airport_id, flight_number, kind, cargo_lb, fuel_price_cents_per_100lb,"
                         " planned_at) SELECT 1, 3, o.airport_id, d.airport_id, '2001', 'passenger', 0, 4100,"
                         " '2026-12-01T12:00:00Z' FROM airport o, airport d WHERE o.icao_code = 'KSAN' AND"
                         " d.icao_code = 'KSLC';"
                         "INSERT INTO planned_flight_journey_leg SELECT 1, journey_leg_id FROM journey_leg"
                         " WHERE seq = 1"));
    std::string error;
    EXPECT_FALSE(deleteJourney(db_, id, &error, "XLY"));
    EXPECT_EQ(error, "Cancel the planned flight XLY 2001 first.");
    EXPECT_TRUE(loadJourney(db_, id).has_value());
}

TEST_F(JourneyStoreTest, FreeFlightCantUseLegNumber) {
    const std::int64_t id = create(northAtlantic());
    const std::string number = loadJourney(db_, id)->legs[1].flightNumber;
    const std::string why = journeyNumberClash(db_, number);
    EXPECT_EQ(why, number + " is a journey leg's flight number (Around the World).");
    EXPECT_EQ(journeyNumberClash(db_, "77"), "");

    std::string error;
    EXPECT_FALSE(planFree(test::k738Ship, number, &error).has_value());
    EXPECT_EQ(error, why);
    EXPECT_TRUE(planFree(test::k738Ship, "77", &error).has_value()) << error;

    const Catalog catalog = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
    const LeaseRequest request{std::nullopt, catalog.type("737-800"), catalog.airframe("737-800 Premium"), number,
                               std::string("KBOS"), test::testAirlineConfig().foundedOn};
    EXPECT_EQ(leaseAirplane(db_, request, Rates{}, 20).refusal, why);
}

TEST_F(JourneyStoreTest, CantReturnShipOnJourney) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    EXPECT_EQ(returnAirplane(db_, bos_, test::testAirlineConfig().foundedOn),
              "Ship 3 is on the journey Around the World: pause it first.");
    ASSERT_TRUE(pauseJourney(db_, id, &error)) << error;
    EXPECT_EQ(returnAirplane(db_, bos_, test::testAirlineConfig().foundedOn), "");
}

TEST_F(JourneyStoreTest, ListOrder) {
    std::string error;
    const std::int64_t planned = create(northAtlantic("A Planned"));
    NewJourney w = west();
    w.name = "B Flying";
    const std::int64_t flying = create(w);
    NewJourney c = west();
    c.name = "C Complete";
    c.firstFlightNumber = 3000;
    const std::int64_t complete = create(c);
    NewJourney p = northAtlantic("D Paused");
    p.firstFlightNumber = 4000;
    const std::int64_t paused = create(p);

    moveShip(kef_, "KSAN");
    ASSERT_TRUE(startJourney(db_, flying, kef_, &error)) << error;
    ASSERT_TRUE(startJourney(db_, paused, bos_, &error)) << error;
    fly(*loadJourney(db_, paused), 0, bos_, "2026-12-02T10:00:00Z");
    ASSERT_TRUE(pauseJourney(db_, paused, &error)) << error;
    const auto cj = loadJourney(db_, complete);
    for (std::size_t i = 0; i < cj->legs.size(); ++i) {
        fly(*cj, i, test::k738Ship, "2026-12-0" + std::to_string(3 + i) + "T10:00:00Z");
    }
    EXPECT_EQ(loadJourney(db_, complete)->state, JourneyState::Complete);
    EXPECT_FALSE(loadJourney(db_, complete)->nextLeg.has_value());

    std::vector<std::int64_t> order;
    for (const JourneyView& j : listJourneys(db_)) order.push_back(j.id);
    EXPECT_EQ(order, (std::vector<std::int64_t>{flying, paused, planned, complete}));
}

// Task 5: a journey leg at full (or carried) load.
namespace {

std::map<std::string, int> byClass(const std::vector<CabinLoad>& cabins) {
    std::map<std::string, int> out;
    for (const CabinLoad& c : cabins) out[c.cabinClass] = c.passengers;
    return out;
}

}  // namespace

TEST_F(JourneyStoreTest, NextLegPlanFullLoad) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    const FlightAirplane a = *loadFlightAirplane(db_, bos_);
    const auto plan = nextLegPlan(db_, a, &error);
    ASSERT_TRUE(plan.has_value()) << error;
    EXPECT_EQ(plan->journeyLegId, loadJourney(db_, id)->legs[0].id);
    EXPECT_EQ(plan->journeyName, "Around the World");
    EXPECT_EQ(plan->destinationIcao, "CYYR");
    EXPECT_EQ(plan->flightNumber, "1201");
    EXPECT_EQ(plan->kind, FlightKind::Passenger);
    EXPECT_EQ(byClass(plan->loads.cabins), (std::map<std::string, int>{{"economy", 148}, {"first", 12}}));
    EXPECT_EQ(plan->loads.cargoLb, fullLoads(a.cabins, a.holds, a.limits, FlightKind::Passenger).cargoLb);
    EXPECT_GT(plan->loads.cargoLb, 0);
    EXPECT_FALSE(plan->connecting);
    EXPECT_EQ(plan->legNumber, 1);
    EXPECT_EQ(plan->legCount, 6);
}

TEST_F(JourneyStoreTest, ConnectingLoadFromPreviousFlightAnyShip) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    const auto j = loadJourney(db_, id);
    fly(*j, 0, bos_, "2026-12-02T10:00:00Z", 7000);  // KBOS → CYYR with 7,000 lb
    ASSERT_TRUE(db_.exec("INSERT INTO flight_cabin (flight_id, cabin_class, passengers) SELECT flight_id, 'first', 12"
                         " FROM journey_leg_flight; INSERT INTO flight_cabin (flight_id, cabin_class, passengers)"
                         " SELECT flight_id, 'economy', 148 FROM journey_leg_flight"));
    ASSERT_TRUE(pauseJourney(db_, id, &error)) << error;
    moveShip(kef_, "CYYR");
    ASSERT_TRUE(resumeJourney(db_, id, kef_, &error)) << error;
    const auto plan = nextLegPlan(db_, *loadFlightAirplane(db_, kef_), &error);
    ASSERT_TRUE(plan.has_value()) << error;
    EXPECT_TRUE(plan->connecting);
    EXPECT_EQ(plan->legNumber, 2);
    EXPECT_EQ(plan->destinationIcao, "BIKF");
    EXPECT_EQ(byClass(plan->loads.cabins), (std::map<std::string, int>{{"economy", 148}, {"first", 12}}));
    EXPECT_EQ(plan->loads.cargoLb, 7000);
    EXPECT_EQ(plan->carriedFromIcao, "KBOS");
}

TEST_F(JourneyStoreTest, NextLegPlanRefusals) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    EXPECT_FALSE(nextLegPlan(db_, *loadFlightAirplane(db_, kef_), &error).has_value());
    EXPECT_EQ(error, "Ship 4 isn't on a journey.");
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    fly(*loadJourney(db_, id), 0, bos_, "2026-12-02T10:00:00Z");
    moveShip(bos_, "KSAN");
    EXPECT_FALSE(nextLegPlan(db_, *loadFlightAirplane(db_, bos_), &error).has_value());
    EXPECT_EQ(error, "Ship 3 is at KSAN; Around the World's next leg starts at CYYR.");
}

TEST_F(JourneyStoreTest, DraftJourneyLegIsFixed) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    const FlightAirplane a = *loadFlightAirplane(db_, bos_);
    const auto plan = nextLegPlan(db_, a, &error);
    ASSERT_TRUE(plan.has_value()) << error;
    FlightDraft d = FlightDraft::forJourneyLeg(a, Rates{}, *plan, checkDestination(db_, a, plan->destinationIcao));
    ASSERT_TRUE(d.journeyLeg().has_value());
    EXPECT_EQ(d.journeyLeg()->journeyLegId, plan->journeyLegId);
    d.setKind(FlightKind::Charter);
    d.setFullyLoaded(false);
    d.setBellyCargo(false);
    d.setFlightNumber("9");
    d.setDestination(checkDestination(db_, a, "KSAN"));
    EXPECT_EQ(d.kind(), FlightKind::Passenger);
    EXPECT_EQ(byClass(d.loads().cabins), byClass(plan->loads.cabins));
    EXPECT_EQ(d.loads().cargoLb, plan->loads.cargoLb);
    EXPECT_EQ(d.flightNumber(), "1201");
    EXPECT_EQ(d.destination().icao, "CYYR");
    EXPECT_TRUE(d.canPlan());
    EXPECT_TRUE(d.preview().has_value());
    const NewPlannedFlight n = d.toNew("2026-12-01T12:00:00Z", {});
    EXPECT_EQ(n.journeyLegId, plan->journeyLegId);
    EXPECT_EQ(n.flightNumber, "1201");
    EXPECT_EQ(n.cargoLb, plan->loads.cargoLb);
}

TEST_F(JourneyStoreTest, PlannedJourneyLegLinkWritten) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    const FlightAirplane a = *loadFlightAirplane(db_, bos_);
    const auto plan = nextLegPlan(db_, a, &error);
    ASSERT_TRUE(plan.has_value()) << error;
    const FlightDraft d =
        FlightDraft::forJourneyLeg(a, Rates{}, *plan, checkDestination(db_, a, plan->destinationIcao));
    ASSERT_TRUE(createPlannedFlight(db_, d.toNew("2026-12-01T12:00:00Z", {}), &error).has_value()) << error;
    const auto planned = currentPlannedFlight(db_);
    ASSERT_TRUE(planned.has_value());
    EXPECT_EQ(planned->journeyLegId, plan->journeyLegId);
    EXPECT_EQ(planned->journeyName, "Around the World");
    EXPECT_EQ(planned->legNumber, 1);
    EXPECT_EQ(planned->legCount, 6);
    EXPECT_TRUE(loadJourney(db_, id)->legs[0].planned);

    const NewPlannedFlight change = d.toNew("2026-12-01T12:30:00Z", {});
    EXPECT_TRUE(updatePlannedFlight(db_, planned->id, change, &error)) << error;  // its own number is fine

    ASSERT_TRUE(cancelPlannedFlight(db_, &error)) << error;
    EXPECT_EQ(count("SELECT COUNT(*) FROM planned_flight_journey_leg"), 0);
    EXPECT_FALSE(currentPlannedFlight(db_).has_value());
}

TEST_F(JourneyStoreTest, PlannedFreeFlightRefusedOnJourney) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    EXPECT_FALSE(planFree(bos_, "77", &error).has_value());
    EXPECT_EQ(error, "Ship 3 is on the journey Around the World: use Continue Journey.");
}

TEST_F(JourneyStoreTest, PlannedWrongLegRefused) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    const FlightAirplane a = *loadFlightAirplane(db_, bos_);
    const auto plan = nextLegPlan(db_, a, &error);
    ASSERT_TRUE(plan.has_value()) << error;
    NewPlannedFlight n =
        FlightDraft::forJourneyLeg(a, Rates{}, *plan, checkDestination(db_, a, plan->destinationIcao))
            .toNew("2026-12-01T12:00:00Z", {});
    n.journeyLegId = loadJourney(db_, id)->legs[3].id;
    EXPECT_FALSE(createPlannedFlight(db_, n, &error).has_value());
    EXPECT_EQ(error, "That isn't Around the World's next leg (leg 1, KBOS–CYYR).");
    n.journeyLegId = plan->journeyLegId;
    n.airplaneId = kef_;  // not on the journey
    EXPECT_FALSE(createPlannedFlight(db_, n, &error).has_value());
    EXPECT_EQ(error, "Ship 4 isn't on a journey.");
    EXPECT_EQ(count("SELECT COUNT(*) FROM planned_flight"), 0);
}

TEST_F(JourneyStoreTest, ChosenStartLegPlanned) {  // D-317: KSLC starts legs 2 and 4
    const std::int64_t id = create(west());
    moveShip(bos_, "KSLC");
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    EXPECT_EQ(loadJourney(db_, id)->nextLeg, 1u);
    const FlightAirplane a = *loadFlightAirplane(db_, bos_);
    const auto plan = nextLegPlan(db_, a, &error, 3);
    ASSERT_TRUE(plan.has_value()) << error;
    EXPECT_EQ(plan->destinationIcao, "KBOS");
    EXPECT_EQ(plan->legNumber, 4);
    const FlightDraft d =
        FlightDraft::forJourneyLeg(a, Rates{}, *plan, checkDestination(db_, a, plan->destinationIcao));
    ASSERT_TRUE(createPlannedFlight(db_, d.toNew("2026-12-01T12:00:00Z", {}), &error).has_value()) << error;
    const auto j = loadJourney(db_, id);
    EXPECT_EQ(j->nextLeg, 3u);
    EXPECT_TRUE(j->legs[3].planned);
    const auto again = nextLegPlan(db_, a, &error);  // the form's reopen check
    ASSERT_TRUE(again.has_value()) << error;
    EXPECT_EQ(again->legNumber, 4);
}

TEST_F(JourneyStoreTest, ChosenStartLegIgnoredWhenNotAChainStart) {
    const std::int64_t id = create(northAtlantic());
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    const auto plan = nextLegPlan(db_, *loadFlightAirplane(db_, bos_), &error, 2);  // BIKF–EIDW, connecting
    ASSERT_TRUE(plan.has_value()) << error;
    EXPECT_EQ(plan->legNumber, 1);
    EXPECT_EQ(plan->destinationIcao, "CYYR");
}

TEST_F(JourneyStoreTest, ChosenStartLegRefusedOnceFlown) {
    const std::int64_t id = create(west());
    moveShip(bos_, "KSLC");
    std::string error;
    ASSERT_TRUE(startJourney(db_, id, bos_, &error)) << error;
    fly(*loadJourney(db_, id), 1, bos_, "2026-12-02T10:00:00Z");  // KSLC → KABQ
    moveShip(bos_, "KSLC");
    const auto j = loadJourney(db_, id);
    EXPECT_EQ(j->nextLeg, 2u);
    EXPECT_FALSE(nextLegPlan(db_, *loadFlightAirplane(db_, bos_), &error, 3).has_value());
    EXPECT_EQ(error, "Ship 3 is at KSLC; Mountain Loop's next leg starts at KABQ.");

    NewPlannedFlight f;
    f.airplaneId = bos_;
    f.originIcao = "KSLC";
    f.destinationIcao = "KBOS";
    f.flightNumber = j->legs[3].flightNumber;
    f.kind = FlightKind::Passenger;
    f.cabins = {{"economy", 100}};
    f.fuelPriceCentsPer100Lb = 4100;
    f.plannedAt = "2026-12-02T12:00:00Z";
    f.journeyLegId = j->legs[3].id;
    EXPECT_FALSE(createPlannedFlight(db_, f, &error).has_value());
    EXPECT_EQ(error, "That isn't Mountain Loop's next leg (leg 3, KABQ–KSLC).");
}

TEST_F(JourneyStoreTest, CanStartAtLeg) {
    const JourneyView w = *loadJourney(db_, create(west()));
    EXPECT_TRUE(canStartAtLeg(w, 1, "KSLC"));
    EXPECT_TRUE(canStartAtLeg(w, 3, "KSLC"));
    EXPECT_FALSE(canStartAtLeg(w, 3, "KSAN"));
    const JourneyView na = *loadJourney(db_, create(northAtlantic()));
    EXPECT_FALSE(canStartAtLeg(na, 2, "BIKF"));
}
