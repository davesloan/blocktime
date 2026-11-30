// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "route_marks.h"

#include <algorithm>
#include <charconv>
#include <cmath>

namespace blocktime {

namespace {

constexpr double kOnLevelFt = 200;      // within this of the level, the airplane is still on it
constexpr double kStepFt = 1000;        // a climb or descent this far from the level changes it
constexpr double kSteadyFpm = 300;      // a new level is steady below this vertical speed...
constexpr int kSteadySamples = 30;      // ...for this many samples (30 s at 1 Hz)

int roundedLevel(double altitudeFt) { return static_cast<int>(std::lround(altitudeFt / 1000.0)) * 1000; }

}  // namespace

std::vector<PlannedStep> parseStepClimbs(std::string_view s) {
    std::vector<std::string_view> parts;
    while (!s.empty()) {
        const std::size_t slash = s.find('/');
        parts.push_back(s.substr(0, slash));
        if (slash == std::string_view::npos) break;
        s.remove_prefix(slash + 1);
    }
    std::vector<PlannedStep> out;
    int previous = -1;
    for (std::size_t i = 0; i + 1 < parts.size(); i += 2) {
        int hundreds = 0;
        const std::string_view level = parts[i + 1];
        if (std::from_chars(level.data(), level.data() + level.size(), hundreds).ec != std::errc{}) break;
        const int feet = hundreds * 100;
        if (i > 0 && feet > previous) out.push_back({std::string(parts[i]), feet});
        previous = feet;
    }
    return out;
}

RouteMarks::RouteMarks(std::optional<double> tocShare, std::vector<double> stepShares, std::optional<double> todShare) {
    if (tocShare) toc_ = RouteMark{MarkKind::Toc, *tocShare, false};
    if (todShare) tod_ = RouteMark{MarkKind::Tod, *todShare, false};
    for (double s : stepShares) steps_.push_back({s, false});
}

void RouteMarks::onPhase(std::string_view phase, double share, double altitudeFt) {
    if (phase == "cruise") {
        toc_ = RouteMark{MarkKind::Toc, share, true};
        // Cruise can begin short of the level (flight 12: about 31,000 ft for FL320), so the level is taken once the
        // airplane has settled, like after a step.
        levelFt_ = roundedLevel(altitudeFt);
        levelLeftShare_ = share;
        changingLevel_ = true;
        steadySamples_ = 0;
    } else if (phase == "descent") {
        tod_ = RouteMark{MarkKind::Tod, share, true};
        std::erase_if(steps_, [](const Step& s) { return !s.reached; });
        levelFt_.reset();  // no steps after the descent starts
    }
}

void RouteMarks::onCruiseSample(double share, double altitudeFt, double verticalSpeedFpm) {
    if (!levelFt_) return;
    if (changingLevel_) {
        steadySamples_ = std::abs(verticalSpeedFpm) < kSteadyFpm ? steadySamples_ + 1 : 0;
        if (steadySamples_ >= kSteadySamples) {
            levelFt_ = roundedLevel(altitudeFt);
            levelLeftShare_ = share;
            changingLevel_ = false;
        }
        return;
    }
    if (std::abs(altitudeFt - *levelFt_) <= kOnLevelFt) {
        levelLeftShare_ = share;
    } else if (altitudeFt >= *levelFt_ + kStepFt) {
        const auto planned = std::find_if(steps_.begin(), steps_.end(), [](const Step& s) { return !s.reached; });
        if (planned != steps_.end()) {
            *planned = Step{levelLeftShare_, true};
        } else {
            steps_.push_back({levelLeftShare_, true});
        }
        changingLevel_ = true;
        steadySamples_ = 0;
    } else if (altitudeFt <= *levelFt_ - kStepFt) {
        changingLevel_ = true;
        steadySamples_ = 0;
    }
}

void RouteMarks::markAllReached() {
    if (toc_) toc_->reached = true;
    if (tod_) tod_->reached = true;
    for (Step& s : steps_) s.reached = true;
    levelFt_.reset();
}

std::vector<RouteMark> RouteMarks::marks() const {
    std::vector<RouteMark> out;
    if (toc_) out.push_back(*toc_);
    std::vector<Step> steps = steps_;
    std::stable_sort(steps.begin(), steps.end(), [](const Step& a, const Step& b) { return a.share < b.share; });
    for (const Step& s : steps) out.push_back({MarkKind::Step, s.share, s.reached});
    if (tod_) out.push_back(*tod_);
    return out;
}

}  // namespace blocktime
