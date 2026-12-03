// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The redesigned Live's odometer counters (docs/dashboard-redesign.md, milestone 20): each wheel's position for a
// value, with an odometer's carries.

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "odometer.h"

using namespace blocktime;

namespace {

std::vector<double> positions(const std::vector<WheelState>& wheels) {
    std::vector<double> out;
    for (const auto& w : wheels) out.push_back(w.position);
    return out;
}

// The digit wheels only (fixed ones left out).
std::vector<double> digitPositions(const std::vector<WheelState>& wheels) {
    std::vector<double> out;
    for (const auto& w : wheels)
        if (w.fixed == 0) out.push_back(w.position);
    return out;
}

std::string whites(const std::vector<WheelState>& wheels) {
    std::string out;
    for (const auto& w : wheels) out += w.white ? 'W' : '-';
    return out;
}

std::string carrying(const std::vector<WheelState>& wheels) {
    std::string out;
    for (const auto& w : wheels) out += w.carrying ? 'C' : '-';
    return out;
}

void expectNear(const std::vector<double>& actual, const std::vector<double>& expected) {
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < actual.size(); ++i) EXPECT_NEAR(actual[i], expected[i], 1e-9) << "wheel " << i;
}

}  // namespace

TEST(Odometer, Layouts) {
    EXPECT_EQ(counterWheels(CounterKind::Ias, 0).size(), 4u);
    const auto mach = counterWheels(CounterKind::Mach, 0);
    ASSERT_EQ(mach.size(), 4u);
    EXPECT_EQ(mach[1].fixed, '.');
    EXPECT_EQ(counterWheels(CounterKind::Gs, 0).size(), 4u);
    EXPECT_EQ(counterWheels(CounterKind::Alt, 0).size(), 6u);
    EXPECT_EQ(counterWheels(CounterKind::Fuel, 0).size(), 6u);
    const auto time = counterWheels(CounterKind::Time, 0);
    ASSERT_EQ(time.size(), 6u);
    EXPECT_EQ(time[3].fixed, ':');
    EXPECT_EQ(time[4].radix, 6);

    EXPECT_EQ(whites(counterWheels(CounterKind::Ias, 0)), "---W");
    EXPECT_EQ(whites(mach), "---W");
    EXPECT_EQ(whites(counterWheels(CounterKind::Gs, 0)), "---W");
    EXPECT_EQ(whites(counterWheels(CounterKind::Alt, 0)), "----WW");
    EXPECT_EQ(whites(counterWheels(CounterKind::Fuel, 0)), "---WWW");
    EXPECT_EQ(whites(time), "-----W");
}

TEST(Odometer, RestsOnDigits) {
    const auto w = counterWheels(CounterKind::Ias, 268);
    expectNear(positions(w), {0, 2, 6, 8});
    EXPECT_EQ(carrying(w), "----");
}

TEST(Odometer, LastWheelTurnsWithTheValue) {
    expectNear(positions(counterWheels(CounterKind::Ias, 268.25)), {0, 2, 6, 8.25});
}

TEST(Odometer, CarryRollsTheWholeChain) {
    const auto rolling = counterWheels(CounterKind::Alt, 9999.5);
    expectNear(positions(rolling), {0, 0.5, 9.5, 9.5, 9.5, 9.5});
    EXPECT_EQ(carrying(rolling), "-CCCC-");
    const auto before = counterWheels(CounterKind::Alt, 9998.5);
    expectNear(positions(before), {0, 0, 9, 9, 9, 8.5});
    EXPECT_EQ(carrying(before), "------");
}

TEST(Odometer, MachFromHundredths) {
    expectNear(digitPositions(counterWheels(CounterKind::Mach, 78)), {0, 7, 8});
}

TEST(Odometer, TimeTensWheelCountsToFive) {
    expectNear(digitPositions(counterWheels(CounterKind::Time, 177)), {0, 0, 2, 5, 7});  // 2:57
    const auto rolling = counterWheels(CounterKind::Time, 59.5);
    expectNear(digitPositions(rolling), {0, 0, 0.5, 5.5, 9.5});
    EXPECT_EQ(carrying(rolling), "--C-C-");
}

TEST(Odometer, ClampsBelowZeroAndAboveCapacity) {
    expectNear(positions(counterWheels(CounterKind::Alt, -11)), {0, 0, 0, 0, 0, 0});
    expectNear(positions(counterWheels(CounterKind::Ias, 12000)), {9, 9, 9, 9});
}
