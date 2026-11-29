// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The debrief's rules (docs/debrief.md sections 2-4): stored measurements (debrief_measure.h) to each check's outcome,
// the landing's 0-5 stars (D-158) and the 0-100 score (D-160). Run every time a score is shown, so a changed rule
// re-scores every flight. Every tolerance, band and point is in debrief_score.cpp, and nowhere else. Pure logic.

#pragma once

#include <optional>
#include <string>
#include <vector>

#include "debrief_measure.h"
#include "flight_stages.h"

namespace blocktime {

enum class CheckState { Passed, Missed, NotChecked };

struct CheckOutcome {
    std::string id;          // "beacon", stable across versions (milestone 17)
    std::string label;       // "Beacon on before pushback"
    std::string shortLabel;  // "Beacon before push": a lamp's name on the debrief page
    Stage stage = Stage::PreDeparture;  // the dashboard stage its window falls in (docs/debrief.md section 2)
    std::string rule;        // "Passes at 10 s or less.", from the tolerances in debrief_score.cpp
    std::string detail;  // "2 min 43 s late"; a not-checked check's reason ("No PMDG data")
    CheckState state = CheckState::NotChecked;
    int points = 0;      // 0, or when missed -6 (-2 for the APU at the gate, D-172)
};

struct ScoredFlight {
    std::vector<CheckOutcome> checks;  // the fourteen, in docs/debrief.md's order
    std::optional<int> stars;          // 0-5; nullopt without a landing
    int landingPoints = 0;             // 0 to -30
    std::optional<int> crosswindKt;    // with a landing
    int score = 0;                     // 0-100
};

ScoredFlight scoreFlight(const FlightMeasurements& m);

// The landing's 0-5 stars (D-158), as scoreFlight gives them; the in-flight panel's LANDING readout uses it.
int landingStars(const LandingFacts& f, Family family);

struct Averages {
    std::optional<double> score, scoreLast10, stars, starsLast10;  // nullopt with no flight (or no landing)
};
Averages averages(const std::vector<ScoredFlight>& newestFirst);

std::string starsText(int stars);  // "★★★☆☆"

// How the score was reached (D-235): "100 − 6 for one missed check − 8 for a ★3 landing".
std::string scoreBreakdown(const ScoredFlight& s);
// What the next star needs and what else took stars off: "★5 needs 240 fpm or less, ★4 360 or less. Nothing else
// took a star off."; "Top marks." at five stars.
std::string nextStarText(const LandingFacts& f, Family family);
// The touchdown in one line (D-263): "Firm, 1.8 m left of the centreline, 1,180 ft past the threshold". The words
// follow the stars' sink bands; the distance and side only when measured (D-262), else the roll's average offset.
std::string touchdownLine(const LandingFacts& f);
// The touchdown's distance from the threshold, rounded to 10 ft: "1,180 ft past the threshold", "120 ft short of the
// threshold", "at the threshold". The score card and the debrief's drawing both use it.
std::string thresholdDistanceText(int pastThresholdM);

// The aim-point zone drawn on the debrief's runway (D-262): information only, never scored.
inline constexpr int kAimZoneFromFt = 1000, kAimZoneToFt = 2000;

// The touchdown pitch, nose up positive, from the sim's value (LandingFacts::simPitchTenths). nullopt: not logged.
std::optional<int> pitchUpTenths(const LandingFacts& f);

}  // namespace blocktime
