// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The header's ticks on the route line (D-273): top of climb, the planned step climbs and top of descent, as shares
// of the route. Each sits at the plan's place until it's flown, then moves to where it happened and is marked
// reached. A step climb is recognised from the samples in cruise: a climb of at least 1,000 ft from the cruise level,
// its tick where the airplane left the old level.

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace blocktime {

struct PlannedStep {
    std::string fix;
    int altitudeFt = 0;
};

// SimBrief's general.stepclimb_string, "KTPA/0320/CIGAR/0340": the planned climbs after the initial level, each above
// the level before it ({"CIGAR", 34000}). A planned step down ("KSAN/0350/LTO/0170") isn't a step climb; "KTPA/0320"
// and "" give none.
std::vector<PlannedStep> parseStepClimbs(std::string_view stepclimbString);

enum class MarkKind { Toc, Step, Tod };

struct RouteMark {
    MarkKind kind = MarkKind::Toc;
    double share = 0;  // 0 at the origin, 1 at the destination
    bool reached = false;
};

class RouteMarks {
public:
    // The plan's shares, in route order. A missing TOC or TOD (no plan, an old OFP) draws nothing until it's flown.
    RouteMarks(std::optional<double> tocShare, std::vector<double> stepShares, std::optional<double> todShare);

    // "cruise" marks TOC reached at `share`; the cruise level (rounded to 1,000 ft) is taken once the airplane has
    // settled, as after a step, since cruise can begin short of it. "descent" marks TOD reached there and drops the
    // planned steps not flown. Other phases change nothing.
    void onPhase(std::string_view phase, double share, double altitudeFt);

    // A sample in cruise. Within 200 ft of the level, `share` is where the level would be left. At the level + 1,000 ft
    // or more, a step is marked at that place: the first planned step not yet flown moves there, or an unplanned one
    // is added. Then the new level is taken after 30 samples with |V/S| under 300 fpm. Going down 1,000 ft or more
    // changes the level the same way, with no mark.
    void onCruiseSample(double share, double altitudeFt, double verticalSpeedFpm);

    // A summary settled before this session: the flight is over, so every tick shows as flown where the plan put it.
    void markAllReached();

    // TOC, then the steps by share, then TOD.
    std::vector<RouteMark> marks() const;

private:
    struct Step {
        double share = 0;
        bool reached = false;
    };

    std::optional<RouteMark> toc_, tod_;
    std::vector<Step> steps_;
    std::optional<int> levelFt_;  // set at cruise
    double levelLeftShare_ = 0;
    bool changingLevel_ = false;
    int steadySamples_ = 0;
};

}  // namespace blocktime
