// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <string>

#include <gtest/gtest.h>

#include "journey_store.h"
#include "leasing.h"
#include "planned_flight.h"
#include "rotation_fixture.h"
#include "rotation_store.h"

using namespace blocktime;

namespace {

class RotationStore : public test::RotationFixture {
protected:
    bool assign(std::int64_t ship, std::string* error = nullptr) {
        std::string e;
        const bool ok = assignShip(db_, journeyId_, ship, "2026-12-04T10:00:00Z", &e);
        if (error) *error = e;
        return ok;
    }
    RotationShipState stateOf(std::int64_t ship) {
        const auto r = loadRotation(db_, journeyId_);
        EXPECT_TRUE(r.has_value());
        for (const RotationShip& s : r->ships) {
            if (s.airplaneId == ship) return s.state;
        }
        ADD_FAILURE() << "ship " << ship << " isn't on the rotation";
        return RotationShipState::Active;
    }
    std::optional<std::int64_t> planFree(std::int64_t ship, std::string* error) {
        const auto airplane = loadFlightAirplane(db_, ship);
        EXPECT_TRUE(airplane.has_value());
        NewPlannedFlight f;
        f.airplaneId = ship;
        f.originIcao = airplane->originIcao;
        f.destinationIcao = "KSAN";
        f.flightNumber = "77";
        f.kind = FlightKind::Passenger;
        f.cabins = {{"economy", 100}};
        f.fuelPriceCentsPer100Lb = 4100;
        f.plannedAt = "2026-12-04T12:00:00Z";
        return createPlannedFlight(db_, f, error);
    }
};

TEST_F(RotationStore, AssignUpToLegsMinusOne) {
    EXPECT_EQ(shipsThatCanJoin(db_, journeyId_), (std::vector<std::int64_t>{3, 4, 5}));
    for (const std::int64_t s : ships_) {
        std::string error;
        EXPECT_TRUE(assign(s, &error)) << error;
    }
    const auto r = loadRotation(db_, journeyId_);
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->maxShips, 3);
    ASSERT_EQ(r->ships.size(), 3u);
    EXPECT_EQ(r->ships[0].label, "Ship 3");
    EXPECT_EQ(r->ships[0].airportIcao, "KSLC");
    EXPECT_EQ(r->ships[0].state, RotationShipState::Active);
    EXPECT_EQ(rotationOfAirplane(db_, 4), journeyId_);
    EXPECT_TRUE(shipsThatCanJoin(db_, journeyId_).empty());
    const std::int64_t extra = test::leaseShipAt(db_, "737-800 Premium", "KSLC");
    std::string error;
    EXPECT_FALSE(assign(extra, &error));
    EXPECT_EQ(error, "West Coast Hops has 3 ships, its most (one fewer than its legs).");
}

TEST_F(RotationStore, AssignRefusals) {
    std::string error;
    const std::int64_t desert = createLoop("Desert Loop", 1400);
    EXPECT_FALSE(assignShip(db_, desert, 3, "2026-12-04T10:00:00Z", &error));
    EXPECT_EQ(error, "Fly every leg of Desert Loop before it can be a rotation.");

    const std::int64_t den = test::leaseShipAt(db_, "737-800 Premium", "KDEN");
    EXPECT_FALSE(assign(den, &error));
    EXPECT_EQ(error, "Ship " + std::to_string(den) + " is at KDEN: assign a ship parked where one of West Coast Hops'"
                     " legs starts.");

    ASSERT_TRUE(startJourney(db_, desert, 3, &error)) << error;
    EXPECT_FALSE(assign(3, &error));
    EXPECT_EQ(error, "Ship 3 is on the journey Desert Loop.");

    ASSERT_TRUE(planFree(4, &error).has_value()) << error;
    EXPECT_FALSE(assign(4, &error));
    EXPECT_EQ(error, "Ship 4 has a flight planned. Settle or cancel it first.");

    EXPECT_TRUE(assign(5, &error)) << error;
    EXPECT_FALSE(assign(5, &error));
    EXPECT_EQ(error, "Ship 5 flies the rotation West Coast Hops.");
}

TEST_F(RotationStore, PauseResumeRemove) {
    std::string error;
    ASSERT_TRUE(assign(3));
    ASSERT_TRUE(pauseShip(db_, 3, &error)) << error;
    EXPECT_EQ(stateOf(3), RotationShipState::Paused);
    EXPECT_FALSE(pauseShip(db_, 3, &error));
    EXPECT_EQ(error, "Ship 3 is already paused.");
    moveShip(3, "KDEN");
    EXPECT_FALSE(resumeShip(db_, 3, "2026-12-04T11:00:00Z", &error));
    EXPECT_EQ(error, "Ship 3 is at KDEN: fly it to where one of West Coast Hops' legs starts first.");
    moveShip(3, "KOAK");
    ASSERT_TRUE(resumeShip(db_, 3, "2026-12-04T11:00:00Z", &error)) << error;
    EXPECT_EQ(stateOf(3), RotationShipState::Active);
    EXPECT_EQ(count("SELECT COUNT(*) FROM rotation_ship WHERE active_since = '2026-12-04T11:00:00Z'"), 1);
    ASSERT_TRUE(removeShip(db_, 3, &error)) << error;
    EXPECT_EQ(stateOf(3), RotationShipState::Removing);
    EXPECT_FALSE(removeShip(db_, 4, &error));
    EXPECT_EQ(error, "Ship 4 isn't on a rotation.");
}

TEST_F(RotationStore, RotationShipRefusals) {
    std::string error;
    ASSERT_TRUE(assign(3));
    const std::string flies = "Ship 3 flies West Coast Hops: pause it on the rotation's page to fly it yourself.";
    EXPECT_EQ(rotationFlyRefusal(db_, 3), flies);
    EXPECT_EQ(rotationFlyRefusal(db_, 4), "");
    EXPECT_FALSE(planFree(3, &error).has_value());
    EXPECT_EQ(error, flies);

    const std::int64_t desert = createLoop("Desert Loop", 1400);
    EXPECT_FALSE(startJourney(db_, desert, 3, &error));
    EXPECT_EQ(error, "Ship 3 flies the rotation West Coast Hops.");
    const auto dj = loadJourney(db_, desert);
    EXPECT_EQ(shipsThatCanFly(db_, *dj), (std::vector<std::int64_t>{4, 5}));

    EXPECT_EQ(returnAirplane(db_, 3, Date{std::chrono::year{2026}, std::chrono::month{12}, std::chrono::day{4}}),
              "Ship 3 flies the rotation West Coast Hops: remove it first.");
    EXPECT_FALSE(deleteJourney(db_, journeyId_, &error));
    EXPECT_EQ(error, "West Coast Hops has ships on its rotation: remove them first.");

    ASSERT_TRUE(pauseShip(db_, 3, &error));
    EXPECT_EQ(rotationFlyRefusal(db_, 3), "");
    EXPECT_TRUE(planFree(3, &error).has_value()) << error;
}

TEST_F(RotationStore, DeleteRefusedWithHistory) {
    ASSERT_TRUE(db_.exec(
        "INSERT INTO ship_day (ship_day_id, airplane_id, journey_id, dispatched_at) VALUES (1, 3, " +
        std::to_string(journeyId_) + ", '2026-12-04T12:30:00Z');"
        "INSERT INTO scheduled_leg (scheduled_leg_id, ship_day_id, journey_leg_id, day_seq, scheduled_out_at,"
        " scheduled_in_at, cargo_lb) SELECT 1, 1, journey_leg_id, 1, '2026-12-04T12:30:00Z', '2026-12-04T14:15:00Z',"
        " 0 FROM journey_leg WHERE seq = 1 AND journey_id = " + std::to_string(journeyId_) + ";"
        "INSERT INTO background_leg VALUES (1, '2026-12-04T12:30:00Z', '2026-12-04T12:36:00Z',"
        " '2026-12-04T14:11:00Z', '2026-12-04T14:15:00Z', 4000, 18000, 9000)"));
    std::string error;
    EXPECT_FALSE(deleteJourney(db_, journeyId_, &error));
    EXPECT_EQ(error, "West Coast Hops has flown background legs, and their history needs it.");
}

TEST_F(RotationStore, BellyCargoOffered) {
    auto r = loadRotation(db_, journeyId_);
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->offersBellyCargo);
    EXPECT_TRUE(r->bellyCargo);
    std::string error;
    ASSERT_TRUE(setBellyCargo(db_, journeyId_, false, &error)) << error;
    EXPECT_FALSE(loadRotation(db_, journeyId_)->bellyCargo);
    const std::int64_t vip = createLoop("VIP Loop", 1500, {}, "737-800 BBJ2 VIP");
    EXPECT_FALSE(loadRotation(db_, vip)->offersBellyCargo);
}

}  // namespace
