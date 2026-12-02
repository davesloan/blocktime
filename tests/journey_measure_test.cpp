// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey's measurements and its GSX gaps (milestone 19a, D-307, docs/journeys.md "Measurements, per leg").

#include <format>
#include <string>

#include <gtest/gtest.h>

#include "journey_measure.h"
#include "journey_store.h"
#include "test_airline.h"

using namespace blocktime;

namespace {

const GroundMinutes k737{5, 5, 10, 8};  // catering, refuelling, boarding, deboarding

LegServices all(double deboarding, double catering, double refuelling, double boarding, int fuelAddedLb = 6000) {
    LegServices s;
    s.deboardingBefore = deboarding;
    s.catering = catering;
    s.refuelling = refuelling;
    s.boarding = boarding;
    s.fuelAddedLb = fuelAddedLb;
    return s;
}

}  // namespace

TEST(JourneyMeasure, NothingMissing) {
    const auto filled = fillServiceGaps({all(5, 2, 3, 8), all(6, 3, 7.5, 9), all(4, 2.5, 2, 7), all(5, 3, 3, 8)}, k737);
    ASSERT_EQ(filled.size(), 4u);
    for (const auto& leg : filled) {
        for (const ServiceMinutes& s : leg) EXPECT_FALSE(s.estimated);
    }
    EXPECT_DOUBLE_EQ(filled[0][kDeboardingBefore].minutes, 5);
    EXPECT_DOUBLE_EQ(filled[1][kRefuelling].minutes, 7.5) << "two refuels on a leg arrive summed";
    EXPECT_DOUBLE_EQ(filled[2][kCatering].minutes, 2.5);
    EXPECT_DOUBLE_EQ(filled[3][kBoarding].minutes, 8);
}

TEST(JourneyMeasure, CateringFromOtherLegs) {
    std::vector<LegServices> legs{all(5, 2.2, 3, 8), all(5, 0, 3, 8), all(5, 3.4, 3, 8), all(5, 3.8, 3, 8)};
    legs[1].catering.reset();
    const auto filled = fillServiceGaps(legs, k737);
    EXPECT_NEAR(filled[1][kCatering].minutes, 3.13, 0.01);
    EXPECT_TRUE(filled[1][kCatering].estimated);
    EXPECT_FALSE(filled[0][kCatering].estimated);
}

TEST(JourneyMeasure, RefuellingAsRate) {
    std::vector<LegServices> legs{all(5, 2, 3, 8, 6000), all(5, 2, 4, 8, 8000), all(5, 2, 0, 8, 10000)};
    legs[2].refuelling.reset();
    const auto filled = fillServiceGaps(legs, k737);
    EXPECT_NEAR(filled[2][kRefuelling].minutes, 5.0, 1e-9);
    EXPECT_TRUE(filled[2][kRefuelling].estimated);
}

TEST(JourneyMeasure, NoFuelAddedNeedsNoRefuelling) {
    std::vector<LegServices> legs{all(5, 2, 3, 8, 6000), all(5, 2, 0, 8, 0)};
    legs[1].refuelling.reset();
    const auto filled = fillServiceGaps(legs, k737);
    EXPECT_DOUBLE_EQ(filled[1][kRefuelling].minutes, 0);
    EXPECT_FALSE(filled[1][kRefuelling].estimated);
}

TEST(JourneyMeasure, FallbackWhenNoLegHasIt) {
    std::vector<LegServices> legs{all(5, 0, 3, 8), all(5, 0, 3, 8), all(5, 0, 3, 8)};
    for (LegServices& l : legs) l.catering.reset();
    legs[1].refuelling.reset();
    legs[0].refuelling.reset();
    legs[2].refuelling.reset();
    const auto filled = fillServiceGaps(legs, k737);
    for (const auto& leg : filled) {
        EXPECT_DOUBLE_EQ(leg[kCatering].minutes, 5);
        EXPECT_TRUE(leg[kCatering].estimated);
        EXPECT_DOUBLE_EQ(leg[kRefuelling].minutes, 5) << "no rate anywhere: the fallback";
        EXPECT_TRUE(leg[kRefuelling].estimated);
    }
}

TEST(JourneyMeasure, ConnectingExpectsOnlyCateringAndRefuelling) {
    std::vector<LegServices> legs{all(5, 2, 3, 8), all(0, 2, 3, 0), all(7, 2, 3, 10)};
    legs[1].connecting = true;
    legs[1].deboardingBefore.reset();
    legs[1].boarding.reset();
    legs[2].deboardingBefore.reset();
    legs[2].boarding.reset();
    const auto filled = fillServiceGaps(legs, k737);
    EXPECT_DOUBLE_EQ(filled[1][kDeboardingBefore].minutes, 0);
    EXPECT_FALSE(filled[1][kDeboardingBefore].estimated);
    EXPECT_DOUBLE_EQ(filled[1][kBoarding].minutes, 0);
    EXPECT_FALSE(filled[1][kBoarding].estimated);
    EXPECT_DOUBLE_EQ(filled[2][kDeboardingBefore].minutes, 5) << "from leg 1 only";
    EXPECT_TRUE(filled[2][kDeboardingBefore].estimated);
    EXPECT_DOUBLE_EQ(filled[2][kBoarding].minutes, 8);
}

// Two settled legs of the test journey (leg 2 connecting), with their phases and services.
TEST(JourneyMeasure, FromTheDatabase) {
    db::Database db = test::testAirline();
    const std::int64_t journeyId = test::createTestJourney(db);
    const JourneyView before = *loadJourney(db, journeyId);
    // Leg 1 KBFI–KSAN: block out 10:00, in 12:30; fuel 0 on record, 20,000 out, 9,400 in; 6,000 lb of cargo.
    const std::int64_t a = test::insertFlownFlight(db, test::k738Ship, "KBFI", "KSAN", "2026-11-23T12:30:00Z", "1201", 6000);
    // Leg 2 KSAN–KBFI (connecting): in at 13:00 the next day.
    const std::int64_t b = test::insertFlownFlight(db, test::k738Ship, "KSAN", "KBFI", "2026-11-24T13:00:00Z", "1202");
    std::string error;
    const auto exec = [&](const std::string& sql) { ASSERT_TRUE(db.exec(sql, &error)) << error << "\n" << sql; };
    exec(std::format("INSERT INTO journey_leg_flight VALUES ({}, {}), ({}, {})", before.legs[0].id, a,
                     before.legs[1].id, b));
    exec(std::format("INSERT INTO flight_cabin (flight_id, cabin_class, passengers) VALUES ({0}, 'first', 12),"
                     " ({0}, 'economy', 148)",
                     a));
    exec(std::format("INSERT INTO flight_phase (flight_id, seq, phase, started_at) VALUES"
                     " ({0}, 0, 'taxi_out', '2026-11-23T10:02:00Z'), ({0}, 1, 'takeoff', '2026-11-23T10:10:00Z'),"
                     " ({0}, 2, 'landing', '2026-11-23T12:15:00Z'), ({0}, 3, 'go_around', '2026-11-23T12:15:30Z'),"
                     " ({0}, 4, 'landing', '2026-11-23T12:25:00Z'), ({0}, 5, 'taxi_in', '2026-11-23T12:26:00Z'),"
                     " ({0}, 6, 'arrived', '2026-11-23T12:29:30Z')",
                     a));
    exec(std::format("INSERT INTO flight_service (flight_id, service, started_at, ended_at) VALUES"
                     " ({0}, 'catering', '2026-11-23T09:40:00Z', '2026-11-23T09:43:00Z'),"
                     " ({0}, 'refuelling', '2026-11-23T09:45:00Z', '2026-11-23T09:47:00Z'),"
                     " ({0}, 'refuelling', '2026-11-23T09:52:00Z', '2026-11-23T09:53:00Z'),"
                     " ({0}, 'boarding', '2026-11-23T09:50:00Z', '2026-11-23T09:58:00Z'),"
                     " ({0}, 'deboarding', '2026-11-23T12:31:00Z', '2026-11-23T12:36:00Z'),"
                     " ({1}, 'catering', '2026-11-24T09:40:00Z', '2026-11-24T09:43:30Z')",
                     a, b));

    const auto m = measureJourney(db, *loadJourney(db, journeyId), k737);
    ASSERT_EQ(m.size(), 2u);
    const LegMeasurement& one = m[0];
    EXPECT_EQ(one.journeyLegId, before.legs[0].id);
    EXPECT_EQ(one.flightId, a);
    EXPECT_EQ(one.blockS, 9000);
    EXPECT_EQ(one.taxiOutS, 480);
    EXPECT_EQ(one.airborneS, 7500) << "to the first landing";
    EXPECT_EQ(one.taxiInS, 210);
    EXPECT_EQ(one.fuelUsedLb, 10600);
    EXPECT_EQ(one.fuelAddedLb, 20000);
    EXPECT_EQ(one.cargoLb, 6000);
    EXPECT_EQ(one.passengers, 160);
    EXPECT_NEAR(one.distanceNm, before.legs[0].distanceNm, 1e-9);
    EXPECT_DOUBLE_EQ(one.catering.minutes, 3);
    EXPECT_DOUBLE_EQ(one.refuelling.minutes, 3) << "two refuels summed";
    EXPECT_DOUBLE_EQ(one.boarding.minutes, 8);
    EXPECT_FALSE(one.boarding.estimated);
    EXPECT_DOUBLE_EQ(one.deboardingBefore.minutes, 8) << "leg 4 isn't flown, and leg 2 is connecting: the fallback";
    EXPECT_TRUE(one.deboardingBefore.estimated);

    const LegMeasurement& two = m[1];
    EXPECT_EQ(two.flightId, b);
    EXPECT_EQ(two.taxiOutS, 0) << "no phases";
    EXPECT_DOUBLE_EQ(two.catering.minutes, 3.5);
    EXPECT_DOUBLE_EQ(two.refuelling.minutes, 3) << "leg 1's rate: 3 min for 20,000 lb";
    EXPECT_TRUE(two.refuelling.estimated);
    EXPECT_DOUBLE_EQ(two.deboardingBefore.minutes, 0) << "connecting";
    EXPECT_FALSE(two.deboardingBefore.estimated);
    EXPECT_DOUBLE_EQ(two.boarding.minutes, 0);
}
