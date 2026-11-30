// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "autopilot_panel.h"

#include <cmath>

namespace blocktime {

McpPanel mcpPanel(const McpWindows& w, const McpLights& l) {
    McpPanel p;
    if (!w.iasBlank) {
        if (w.iasMach < 10) {
            p.mach = std::round(static_cast<double>(w.iasMach) * 100.0) / 100.0;
        } else {
            p.iasKt = static_cast<int>(std::lround(w.iasMach));
        }
    }
    p.headingDeg = w.headingDeg;
    p.altitudeFt = w.altitudeFt;
    if (!w.vsBlank) p.vsFpm = w.vsFpm;
    p.lateral = l.app                ? "APP"
                : (l.loc || l.vorLoc) ? "LOC"
                : l.lnav              ? "LNAV"
                : l.hdgHold           ? "HDG HOLD"
                : l.hdgSel            ? "HDG SEL"
                                      : "";
    p.vertical = l.vnav               ? "VNAV"
                 : l.lvlChg           ? "LVL CHG"
                 : l.flch             ? "FLCH"
                 : (l.vs || l.vsFpa)  ? "V/S"
                 : l.altHold          ? "ALT HOLD"
                                      : "";
    p.ap = l.ap;
    p.at = l.at;
    return p;
}

nlohmann::json toJson(const McpPanel& p) {
    const auto orNull = [](const auto& v) { return v ? nlohmann::json(*v) : nlohmann::json(nullptr); };
    return {{"ias_kt", orNull(p.iasKt)}, {"mach", orNull(p.mach)},   {"hdg", p.headingDeg},
            {"alt_ft", p.altitudeFt},    {"vs_fpm", orNull(p.vsFpm)}, {"lateral", p.lateral},
            {"vertical", p.vertical},    {"ap", p.ap},                {"at", p.at}};
}

void AutopilotPanelMonitor::onPanel(const McpPanel& panel, TimePoint now) {
    if (pending_ && *pending_ == panel) return;
    pending_ = panel;
    changedAt_ = now;
}

std::optional<nlohmann::json> AutopilotPanelMonitor::due(TimePoint now) {
    if (!pending_ || (written_ && *written_ == *pending_) || now - changedAt_ < kPanelSettle) return std::nullopt;
    written_ = pending_;
    return toJson(*pending_);
}

void AutopilotPanelMonitor::reset() {
    pending_.reset();
    written_.reset();
    changedAt_ = {};
}

}  // namespace blocktime
