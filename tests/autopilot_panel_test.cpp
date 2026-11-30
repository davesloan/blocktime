// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The autopilot panel (D-276): the MCP's windows and modes from the PMDG data, written once settled.

#include <chrono>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "autopilot_panel.h"

using namespace blocktime;
using namespace std::chrono_literals;

namespace {

const TimePoint t0 = std::chrono::system_clock::time_point{} + std::chrono::hours(500000);

McpPanel panel(int headingDeg) {
    McpWindows w;
    w.iasMach = 250;
    w.headingDeg = headingDeg;
    w.altitudeFt = 10000;
    w.vsFpm = 0;
    w.vsBlank = true;
    McpLights l{};
    l.lnav = true;
    l.vnav = true;
    l.ap = true;
    return mcpPanel(w, l);
}

}  // namespace

TEST(AutopilotPanel, MachBelowTen) {
    McpWindows w;
    w.iasMach = 0.784f;
    const McpPanel p = mcpPanel(w, McpLights{});
    EXPECT_FALSE(p.iasKt.has_value());
    ASSERT_TRUE(p.mach.has_value());
    EXPECT_DOUBLE_EQ(*p.mach, 0.78);
    w.iasMach = 288;
    const McpPanel k = mcpPanel(w, McpLights{});
    EXPECT_EQ(k.iasKt, 288);
    EXPECT_FALSE(k.mach.has_value());
}

// Review Focus 4: a blank IAS or V/S window logs null, not 0.
TEST(AutopilotPanel, BlankWindowsAreNull) {
    McpWindows w;
    w.iasMach = 250;
    w.iasBlank = true;
    w.vsFpm = 0;
    w.vsBlank = true;
    const nlohmann::json j = toJson(mcpPanel(w, McpLights{}));
    EXPECT_TRUE(j.at("ias_kt").is_null());
    EXPECT_TRUE(j.at("mach").is_null());
    EXPECT_TRUE(j.at("vs_fpm").is_null());
    w.vsBlank = false;
    w.vsFpm = -1500;
    EXPECT_EQ(toJson(mcpPanel(w, McpLights{})).at("vs_fpm"), -1500);
}

TEST(AutopilotPanel, LateralWords) {
    McpLights l{};
    EXPECT_EQ(mcpPanel({}, l).lateral, "");
    l.hdgSel = true;
    EXPECT_EQ(mcpPanel({}, l).lateral, "HDG SEL");
    l.hdgHold = true;
    EXPECT_EQ(mcpPanel({}, l).lateral, "HDG HOLD");
    l.lnav = true;
    EXPECT_EQ(mcpPanel({}, l).lateral, "LNAV");
    l.vorLoc = true;
    EXPECT_EQ(mcpPanel({}, l).lateral, "LOC");
    l.vorLoc = false;
    l.loc = true;
    EXPECT_EQ(mcpPanel({}, l).lateral, "LOC");
    l.app = true;
    EXPECT_EQ(mcpPanel({}, l).lateral, "APP");
}

TEST(AutopilotPanel, VerticalWords) {
    McpLights l{};
    EXPECT_EQ(mcpPanel({}, l).vertical, "");
    l.altHold = true;
    EXPECT_EQ(mcpPanel({}, l).vertical, "ALT HOLD");
    l.vsFpa = true;
    EXPECT_EQ(mcpPanel({}, l).vertical, "V/S");
    l.flch = true;
    EXPECT_EQ(mcpPanel({}, l).vertical, "FLCH");
    l.lvlChg = true;
    EXPECT_EQ(mcpPanel({}, l).vertical, "LVL CHG");
    l.vnav = true;
    EXPECT_EQ(mcpPanel({}, l).vertical, "VNAV");
}

TEST(AutopilotPanel, WrittenOnceSettled) {
    AutopilotPanelMonitor m;
    m.onPanel(panel(130), t0);
    EXPECT_FALSE(m.due(t0 + 2s).has_value());
    const auto first = m.due(t0 + 3s);
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->at("hdg"), 130);
    EXPECT_EQ(first->at("lateral"), "LNAV");
    EXPECT_EQ(first->at("vertical"), "VNAV");
    EXPECT_EQ(first->at("ap"), true);
    EXPECT_EQ(first->at("at"), false);
    EXPECT_FALSE(m.due(t0 + 10s).has_value());  // nothing new since
}

// Review Focus 4: a heading knob spun 130 → 240 over 10 s, a step every 100 ms, writes one line, 3 s after the last.
TEST(AutopilotPanel, KnobSpinWritesOneLine) {
    AutopilotPanelMonitor m;
    m.onPanel(panel(130), t0);
    ASSERT_TRUE(m.due(t0 + 3s).has_value());
    const TimePoint start = t0 + 5s;
    int lines = 0;
    std::optional<nlohmann::json> written;
    TimePoint writtenAt{};
    for (int i = 0; i <= 200; ++i) {  // 20 s of 100 ms polls
        const TimePoint now = start + std::chrono::milliseconds(100 * i);
        if (i <= 100) m.onPanel(panel(130 + (110 * i) / 100), now);
        if (auto j = m.due(now)) {
            ++lines;
            written = j;
            writtenAt = now;
        }
    }
    EXPECT_EQ(lines, 1);
    ASSERT_TRUE(written.has_value());
    EXPECT_EQ(written->at("hdg"), 240);
    EXPECT_EQ(writtenAt, start + 10s + 3s);
}

TEST(AutopilotPanel, NothingNewNothingWritten) {
    AutopilotPanelMonitor m;
    m.onPanel(panel(130), t0);
    ASSERT_TRUE(m.due(t0 + 3s).has_value());
    m.onPanel(panel(130), t0 + 4s);
    EXPECT_FALSE(m.due(t0 + 8s).has_value());
    m.reset();
    m.onPanel(panel(130), t0 + 9s);
    EXPECT_TRUE(m.due(t0 + 12s).has_value());  // a new session writes its first panel again
}
