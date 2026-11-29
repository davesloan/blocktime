// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Times on screen in the PC's own time zone (D-264), checked in Los Angeles so the tests don't depend on the
// machine's zone.

#include <chrono>

#include <gtest/gtest.h>

#include "local_time.h"

using namespace blocktime;

namespace {

const std::chrono::time_zone* la() { return std::chrono::locate_zone("America/Los_Angeles"); }

// Every other test in this program sees screen times in UTC, whatever the machine's zone (D-264).
const bool kPinned = (setDisplayZone(std::chrono::locate_zone("UTC")), true);

}  // namespace

TEST(LocalTime, ClockInZone) { EXPECT_EQ(localClock("2026-11-25T18:23:00Z", la()), "10:23 AM"); }

TEST(LocalTime, MillisecondsAreRead) { EXPECT_EQ(localClock("2026-11-25T20:05:59.837Z", la()), "12:05 PM"); }

TEST(LocalTime, DateCrossesMidnight) {
    const char* at = "2026-11-26T06:30:00Z";  // 10:30 PM the evening before in Los Angeles
    EXPECT_EQ(localDate(at, la()), "25 Nov 2026");
    EXPECT_EQ(localDayMonth(at, la()), "25 Nov");
    EXPECT_EQ(localClock(at, la()), "10:30 PM");
}

TEST(LocalTime, SummerOffset) {
    EXPECT_EQ(localClock("2026-07-01T19:00:00Z", la()), "12:00 PM");
    EXPECT_EQ(utcOffsetText("2026-07-01T19:00:00Z", la()), "UTC−7");
    EXPECT_EQ(utcOffsetText("2026-11-25T19:00:00Z", la()), "UTC−8");
    EXPECT_EQ(utcOffsetText("2026-11-25T19:00:00Z", std::chrono::locate_zone("Asia/Kolkata")), "UTC+5:30");
}

TEST(LocalTime, MidnightAndNoon) {
    EXPECT_EQ(localClock("2026-11-25T08:05:00Z", la()), "12:05 AM");
    EXPECT_EQ(localClock("2026-11-25T20:00:00Z", la()), "12:00 PM");
}

TEST(LocalTime, Unparsable) {
    EXPECT_EQ(localClock("", la()), "");
    EXPECT_EQ(localClock("garbage", la()), "");
    EXPECT_EQ(localDate("2026-13-45T00:00:00Z", la()), "");
}

TEST(LocalTime, TestsPinTheDisplayZone) {
    EXPECT_TRUE(kPinned);
    EXPECT_EQ(localClock("2026-11-25T18:23:00Z"), "6:23 PM");
}
