// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <chrono>
#include <sstream>

#include <gtest/gtest.h>

#include "dates.h"

using namespace blocktime;
using namespace std::chrono;

namespace {
constexpr Date d(int y, unsigned m, unsigned day) { return Date{year{y}, month{m}, std::chrono::day{day}}; }
}  // namespace

TEST(Dates, ParseRejectsBadShapes) {
    EXPECT_EQ(parseDate("2026-11-22"), d(2026, 11, 22));
    EXPECT_FALSE(parseDate("2026-11-31").has_value());
    EXPECT_FALSE(parseDate("2026-1-22").has_value());
    EXPECT_FALSE(parseDate("2026-11-22T00:00:00Z").has_value());
    EXPECT_FALSE(parseDate("").has_value());
    EXPECT_FALSE(parseDate("2026/11/22").has_value());
}

TEST(Dates, FormatDate) { EXPECT_EQ(formatDate(d(2026, 1, 5)), "2026-01-05"); }

TEST(Dates, LeasePeriodsClampToMonthEnd) {
    const Date leased = d(2027, 1, 31);
    EXPECT_EQ(leasePeriodStart(leased, 0), leased);
    EXPECT_EQ(leasePeriodStart(leased, 1), d(2027, 2, 28));
    EXPECT_EQ(leasePeriodStart(leased, 2), d(2027, 3, 31));
    EXPECT_EQ(leasePeriodStart(leased, 13), d(2028, 2, 29));
    EXPECT_EQ(leasePeriodStart(d(2026, 11, 22), 2), d(2027, 1, 22));
}

TEST(Dates, LeasePeriodText) {
    EXPECT_EQ(formatLeasePeriod(d(2026, 11, 22), d(2026, 12, 22)), "22 Nov – 21 Dec");
    EXPECT_EQ(formatLeasePeriod(d(2027, 1, 31), d(2027, 2, 28)), "31 Jan – 27 Feb");
}

TEST(Dates, InstantShape) { EXPECT_EQ(formatInstant(d(2026, 11, 22)), "2026-11-22T00:00:00Z"); }

TEST(Dates, DayMonthYear) { EXPECT_EQ(formatDayMonthYear(d(2026, 11, 2)), "2 Nov 2026"); }

TEST(Dates, LocalHourInSeattle) {
    const auto at = [](const char* text) {
        std::istringstream in(text);
        sys_seconds t;
        in >> parse("%Y-%m-%dT%H:%M:%SZ", t);
        return t;
    };
    EXPECT_EQ(localHour("America/Los_Angeles", at("2026-11-23T03:00:00Z")), 19);  // PST
    EXPECT_EQ(localHour("America/Los_Angeles", at("2026-07-01T03:00:00Z")), 20);  // PDT
    EXPECT_FALSE(localHour("Not/AZone", at("2026-07-01T03:00:00Z")).has_value());
}

// Milestone 21 (D-337, D-338): the dispatcher's local times.
namespace {
sys_seconds at(const char* text) { return parseInstant(text).value(); }
}  // namespace

TEST(Dates, InstantRoundTrip) {
    EXPECT_EQ(formatInstant(at("2026-12-04T12:30:00Z")), "2026-12-04T12:30:00Z");
    EXPECT_FALSE(parseInstant("2026-12-04 12:30:00").has_value());
    EXPECT_FALSE(parseInstant("2026-12-04T12:30:00.123Z").has_value());
}

TEST(Dates, NextLocalTime) {
    EXPECT_EQ(nextLocalTime("America/Denver", at("2026-12-04T00:00:00Z"), 5, 30), at("2026-12-04T12:30:00Z"));
    EXPECT_EQ(nextLocalTime("America/Denver", at("2026-12-04T12:30:00Z"), 5, 30), at("2026-12-05T12:30:00Z"));
    EXPECT_FALSE(nextLocalTime("Nowhere/Atlantis", at("2026-12-04T00:00:00Z"), 5, 30).has_value());
}

TEST(Dates, NextLocalTimeAcrossDstEnd) {
    // DST ends at 2 AM PDT on 1 Nov 2026; 5:30 that morning is PST.
    EXPECT_EQ(nextLocalTime("America/Los_Angeles", at("2026-11-01T06:00:00Z"), 5, 30), at("2026-11-01T13:30:00Z"));
}

TEST(Dates, LocalMinuteOfDay) {
    EXPECT_EQ(localMinuteOfDay("America/Los_Angeles", at("2026-12-05T07:00:00Z")), 1380);
    EXPECT_EQ(localMinuteOfDay("America/Phoenix", at("2026-12-04T12:30:00Z")), 330);
}
