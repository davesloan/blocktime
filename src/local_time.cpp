// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "local_time.h"

#include <charconv>
#include <cstdlib>
#include <format>
#include <optional>

namespace blocktime {

namespace {

using namespace std::chrono;

bool number(std::string_view s, std::size_t at, std::size_t len, int& out) {
    if (at + len > s.size()) return false;
    const auto r = std::from_chars(s.data() + at, s.data() + at + len, out);
    return r.ec == std::errc() && r.ptr == s.data() + at + len;
}

std::optional<sys_seconds> parse(std::string_view s) {
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, se = 0;
    if (s.size() < 20 || s[4] != '-' || s[7] != '-' || s[10] != 'T' || s[13] != ':' || s[16] != ':' || s.back() != 'Z')
        return std::nullopt;
    if (!number(s, 0, 4, y) || !number(s, 5, 2, mo) || !number(s, 8, 2, d) || !number(s, 11, 2, h) ||
        !number(s, 14, 2, mi) || !number(s, 17, 2, se))
        return std::nullopt;
    const year_month_day date{year{y}, month{static_cast<unsigned>(mo)}, day{static_cast<unsigned>(d)}};
    if (!date.ok() || h > 23 || mi > 59 || se > 60) return std::nullopt;
    return sys_days{date} + hours{h} + minutes{mi} + seconds{se};
}

std::optional<local_seconds> local(std::string_view iso, const time_zone* zone) {
    const auto at = parse(iso);
    if (!at || !zone) return std::nullopt;
    return zoned_time{zone, *at}.get_local_time();
}

constexpr const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                   "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

const time_zone* g_zone = nullptr;

}  // namespace

const time_zone* displayZone() { return g_zone ? g_zone : current_zone(); }
void setDisplayZone(const time_zone* zone) { g_zone = zone; }

std::string localClock(std::string_view isoUtc, const time_zone* zone) {
    const auto t = local(isoUtc, zone);
    if (!t) return {};
    const hh_mm_ss hms{*t - floor<days>(*t)};
    const int h = static_cast<int>(hms.hours().count());
    return std::format("{}:{:02} {}", h % 12 == 0 ? 12 : h % 12, hms.minutes().count(), h < 12 ? "AM" : "PM");
}

std::string localDayMonth(std::string_view isoUtc, const time_zone* zone) {
    const auto t = local(isoUtc, zone);
    if (!t) return {};
    const year_month_day d{floor<days>(*t)};
    return std::format("{} {}", static_cast<unsigned>(d.day()), kMonths[static_cast<unsigned>(d.month()) - 1]);
}

std::string localDate(std::string_view isoUtc, const time_zone* zone) {
    const auto t = local(isoUtc, zone);
    if (!t) return {};
    const year_month_day d{floor<days>(*t)};
    return localDayMonth(isoUtc, zone) + " " + std::to_string(static_cast<int>(d.year()));
}

std::string utcOffsetText(std::string_view isoUtc, const time_zone* zone) {
    const auto at = parse(isoUtc);
    if (!at || !zone) return {};
    const auto offset = duration_cast<minutes>(zone->get_info(*at).offset).count();
    const auto a = std::abs(offset);
    std::string out = std::string("UTC") + (offset < 0 ? "−" : "+") + std::to_string(a / 60);
    if (a % 60 != 0) out += std::format(":{:02}", a % 60);
    return out;
}

}  // namespace blocktime
