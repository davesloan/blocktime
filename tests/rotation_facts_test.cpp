// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>

#include "catalog.h"
#include "rotation_facts.h"
#include "rotation_fixture.h"

using namespace blocktime;

namespace {

class RotationFactsTest : public test::RotationFixture {
protected:
    Catalog catalog_ = loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr);
};

TEST_F(RotationFactsTest, WestCoastHops) {
    const auto f = rotationFacts(db_, catalog_, journeyId_);
    ASSERT_TRUE(f.has_value());
    EXPECT_EQ(f->name, "West Coast Hops");
    EXPECT_EQ(f->family, "737");
    EXPECT_EQ(f->role, "airliner");
    EXPECT_TRUE(f->bellyCargo);
    EXPECT_EQ(f->layout.layoutName, "737-800 Premium");
    ASSERT_EQ(f->legs.size(), 4u);
    const RotationLeg& l1 = f->legs[0];
    EXPECT_EQ(l1.originIcao, "KSLC");
    EXPECT_EQ(l1.destinationIcao, "KPHX");
    EXPECT_EQ(l1.originZone, "America/Denver");
    EXPECT_EQ(l1.destinationZone, "America/Phoenix");
    EXPECT_FALSE(l1.flightNumber.empty());
    EXPECT_EQ(l1.measured.blockS, 6300);
    EXPECT_EQ(l1.measured.airborneS, 95 * 60);
    EXPECT_EQ(l1.outToTakeoffS, 6 * 60);
    EXPECT_EQ(l1.landingToInS, 4 * 60);
    EXPECT_EQ(l1.measured.fuelUsedLb, 9000);
    EXPECT_EQ(l1.fuelOutLb, 18000);
    EXPECT_EQ(l1.cargoFlownLb, 2000);
    ASSERT_EQ(l1.cabinsFlown.size(), 2u);
    EXPECT_EQ(l1.originParking, "Gate SLC");
    EXPECT_EQ(l1.arrivalParking, "Gate PHX");
    ASSERT_EQ(l1.phases.size(), 10u);
    EXPECT_EQ(l1.phases.front().phase, "pushback");
    EXPECT_EQ(l1.phases.front().offsetS, 0);
    EXPECT_EQ(l1.phases.back().phase, "arrived");
    EXPECT_EQ(l1.phases.back().offsetS, 6300);
    EXPECT_EQ(f->legs[1].groundBeforeS, 3600);  // deboarding 15 + max(catering 20, refuelling 15) + boarding 25
    EXPECT_EQ(f->legs[1].prepBeforeS, 2700);
}

TEST_F(RotationFactsTest, ConnectingStopIsTheLongerService) {
    const std::int64_t j = createLoop("Chain Loop", 1400, {3});
    const auto view = loadJourney(db_, j);
    for (std::size_t i = 0; i < view->legs.size(); ++i) flyLeg(view->legs[i], 5 + static_cast<int>(i));
    const auto f = rotationFacts(db_, catalog_, j);
    ASSERT_TRUE(f.has_value());
    EXPECT_TRUE(f->legs[2].connecting);
    EXPECT_EQ(f->legs[2].groundBeforeS, 1200);  // a connecting stop: only max(catering, refuelling)
    EXPECT_EQ(f->legs[2].prepBeforeS, 1200);
}

}  // namespace
