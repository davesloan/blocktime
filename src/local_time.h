// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Every clock time and date the screens show is in the PC's own time zone (D-264), in the dashboard's form: "10:23 AM",
// "25 Nov 2026". Storage and the event log stay UTC (D-081). Each function takes the zone so tests can pin one.

#pragma once

#include <chrono>
#include <string>
#include <string_view>

namespace blocktime {

// The zone the screens use: the PC's (current_zone()), unless a test program pinned one with setDisplayZone.
const std::chrono::time_zone* displayZone();
void setDisplayZone(const std::chrono::time_zone* zone);

// "" for an instant that isn't "YYYY-MM-DDTHH:MM:SS[.fff]Z".
std::string localClock(std::string_view isoUtc, const std::chrono::time_zone* zone = displayZone());
std::string localDate(std::string_view isoUtc, const std::chrono::time_zone* zone = displayZone());
std::string localDayMonth(std::string_view isoUtc, const std::chrono::time_zone* zone = displayZone());
// "UTC−8", "UTC+5:30" at that instant.
std::string utcOffsetText(std::string_view isoUtc, const std::chrono::time_zone* zone = displayZone());

}  // namespace blocktime
