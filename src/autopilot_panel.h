// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The autopilot panel (D-276): the PMDG MCP's windows (speed, heading, altitude, vertical speed) and its lit mode
// switches, turned into one `autopilot_panel` event written once the panel has settled, so a knob spun through a range
// gives one line, not dozens. Read from the PMDG SDK data by the probes; plain logic here.

#pragma once

#include <chrono>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

namespace blocktime {

using TimePoint = std::chrono::system_clock::time_point;

// The windows as the PMDG data has them.
struct McpWindows {
    float iasMach = 0;  // knots, or a mach below 10
    bool iasBlank = false;
    int headingDeg = 0;
    int altitudeFt = 0;
    int vsFpm = 0;
    bool vsBlank = false;
};

// The mode switches' lights; each type's decoder sets the ones it has (the 777 has no HDG SEL light).
struct McpLights {
    bool lnav = false, hdgSel = false, hdgHold = false, vorLoc = false, loc = false, app = false;
    bool vnav = false, lvlChg = false, flch = false, vs = false, vsFpa = false, altHold = false;
    bool ap = false, at = false;
};

struct McpPanel {
    std::optional<int> iasKt;    // nullopt while blank or showing a mach
    std::optional<double> mach;  // to 0.01
    int headingDeg = 0;
    int altitudeFt = 0;
    std::optional<int> vsFpm;    // nullopt while blank
    std::string lateral, vertical;  // "LNAV", "VNAV"…; "" with no light lit
    bool ap = false, at = false;
    bool operator==(const McpPanel&) const = default;
};

// Lateral: the first lit of APP, LOC (VOR/LOC on the 737), LNAV, HDG HOLD, HDG SEL. Vertical: the first lit of VNAV,
// LVL CHG, FLCH, V/S (V/S-FPA on the 777), ALT HOLD.
McpPanel mcpPanel(const McpWindows& windows, const McpLights& lights);

// ias_kt, mach, hdg, alt_ft, vs_fpm (each null when unset), lateral, vertical, ap, at.
nlohmann::json toJson(const McpPanel& panel);

inline constexpr std::chrono::seconds kPanelSettle{3};

class AutopilotPanelMonitor {
public:
    void onPanel(const McpPanel& panel, TimePoint now);
    // The panel's JSON once it differs from the last one written and has stayed unchanged for kPanelSettle. The first
    // panel of a session is written once it settles.
    std::optional<nlohmann::json> due(TimePoint now);
    void reset();  // a new sim session

private:
    std::optional<McpPanel> pending_, written_;
    TimePoint changedAt_{};
};

}  // namespace blocktime
