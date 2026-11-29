// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "debrief_score.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <iterator>
#include <map>
#include <numbers>

namespace blocktime {

namespace {

// The tolerances (D-160, docs/debrief.md section 2).
constexpr int kBeaconLateS = static_cast<int>(kBeaconTolerance.count());
constexpr int kTaxiMaxKt = 30;
constexpr int kBaroOffTenths = kBaroToleranceTenths;  // 1 hPa
constexpr int kOver250S = 10;
constexpr int kStdLateS = static_cast<int>(kStdTolerance.count());
constexpr int kDestinationBaroLateS = static_cast<int>(kDestinationBaroDelay.count());  // D-254
constexpr int kStableSinkFpm = 1000;
constexpr int kStableVrefBelowKt = -5, kStableVrefAboveKt = 20;
constexpr int kStrobesOffS = static_cast<int>(kStrobesTolerance.count());
constexpr int kMissedPoints = -6;
constexpr int kApuGatePoints = -2;  // Dave: only about 2 points, since he may switch it on once parked (D-172, D-173)

// The landing (D-158).
constexpr int kStarBandsFpm[] = {240, 360, 600, 900, 1200};  // up to each: 5, 4, 3, 2, 1 stars; above: 0
constexpr int kCrosswindKt = 15;
constexpr int kBankTenths = 50;
constexpr int kPitchMaxTenths737 = 80, kPitchMaxTenths777 = 75;
// PLANE PITCH DEGREES' sign: nose up is negative, as the SDK documents. Confirmed in the milestone 10 sim test
// (2026-11-25): a 100 fpm, 1.11 G touchdown in the BBJ2 logged -1.9. If it ever proves wrong, flip this and every
// stored flight re-scores (D-160).
constexpr int kSimPitchNoseUp = -1;
constexpr int kVrefSpreadKt = 10;
constexpr int kGCapTwo = 170, kGCapOne = 200;  // hundredths of G
constexpr int kLandingPoints[] = {-30, -20, -14, -8, -4, 0};  // by stars, 0-5

int crosswindKt(const LandingFacts& f) {
    const double off = (f.windDirDeg - f.headingTrueDeg) * std::numbers::pi / 180.0;
    return static_cast<int>(std::lround(std::abs(f.windKt * std::sin(off))));
}

std::string duration(int s) {
    if (s < 60) return std::format("{} s", s);
    if (s % 60 == 0) return std::format("{} min", s / 60);
    return std::format("{} min {} s", s / 60, s % 60);
}

std::string thousands(int n) {
    const std::string digits = std::to_string(std::abs(n));
    std::string out;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return n < 0 ? "-" + out : out;
}

std::string withinHpa() { return std::format("Passes within {} hPa.", kBaroOffTenths / 10); }

std::string stableRule() {
    const auto signedKt = [](int v) { return (v < 0 ? std::string("\u2212") : std::string("+")) + std::to_string(std::abs(v)); };
    return std::format("Passes with gear down, landing flaps, sink {} fpm or less, VREF {} to {} kt and lined up.",
                       thousands(kStableSinkFpm), signedKt(kStableVrefBelowKt), signedKt(kStableVrefAboveKt));
}

std::string hpaOff(int tenths) { return std::format("{}.{} hPa off", tenths / 10, tenths % 10); }

std::string reasonText(const std::string& reason) {
    if (reason == "no_pmdg_data") return "No PMDG data";
    if (reason == "no_vref") return "VREF not entered";
    if (reason == "no_atis") return "No ATIS logged";
    if (reason == "diverted") return "Diverted";
    return "Not reached";
}

class Scorer {
public:
    explicit Scorer(const FlightMeasurements& m) : m_(m) {
        for (const auto& v : m.values) values_[v.part] = v.value;
        for (const auto& s : m.skipped) skips_[s.part] = s.reason;
    }

    ScoredFlight run() {
        ScoredFlight s;
        add(s, {"beacon", "Beacon on before pushback", "Beacon before push", Stage::PreDeparture,
                 std::format("Passes at {} s or less.", kBeaconLateS)},
            {"beacon_late_s"}, [&] {
            const int v = at("beacon_late_s");
            return std::pair{v <= kBeaconLateS, v == 0 ? std::string("On before pushback") : duration(v) + " late"};
        });
        add(s, {"belts_departure", "Seat belt sign, taxi to transition altitude", "Seat belts to TA", Stage::Departure,
                 "Passes when on throughout."},
            {"belts_off_departure_s"},
            [&] { return offFor("belts_off_departure_s"); });
        add(s, {"taxi_speed", "Taxi speed", "Taxi speed", Stage::Departure, std::format("Passes at {} kt or less.", kTaxiMaxKt)},
            {"taxi_max_kt"}, [&] {
            const int v = at("taxi_max_kt");
            return std::pair{v <= kTaxiMaxKt, std::format("{} kt", v)};
        });
        add(s, {"origin_altimeter", "Origin altimeter", "Origin altimeter", Stage::Departure, withinHpa()},
            {"origin_baro_off_tenths"}, [&] { return baro("origin_baro_off_tenths"); });
        add(s, {"takeoff_lights", "Lights for takeoff", "Lights for takeoff", Stage::Departure,
                 "Passes with strobes and landing lights on."},
            {"takeoff_strobes", "takeoff_landing_lights"}, [&] { return takeoffLights(); });
        add(s, {"speed_250", "250 kt below 10,000 ft", "250 kt below 10,000", Stage::Climb,
                 std::format("Passes with {} s or less above 260 kt.", kOver250S)},
            {"over_250_s"}, [&] {
            const int v = at("over_250_s");
            return std::pair{v <= kOver250S, v == 0 ? std::string("Never above 260 kt") : duration(v) + " above 260 kt"};
        });
        add(s, {"std", "STD by the transition altitude", "STD by TA", Stage::Climb,
                 std::format("Passes at {} s or less.", kStdLateS)},
            {"std_late_s"}, [&] {
            const int v = at("std_late_s");
            return std::pair{v <= kStdLateS, v == 0 ? std::string("Set by the transition altitude")
                                                    : duration(v) + " after the transition altitude"};
        });
        add(s, {"belts_descent", "Seat belt sign for the descent", "Seat belts, descent", Stage::Descent,
                 "Passes when on throughout."},
            {"belts_off_descent_s"}, [&] { return offFor("belts_off_descent_s"); });
        // D-254: seconds late from 0.18.1; flights settled before it keep their hPa and the old rule.
        if (has("destination_baro_off_tenths") || skips_.contains("destination_baro_off_tenths")) {
            add(s, {"destination_altimeter", "Destination altimeter", "Dest. altimeter", Stage::Descent, withinHpa()},
                {"destination_baro_off_tenths"},
                [&] { return baro("destination_baro_off_tenths"); });
        } else {
            add(s, {"destination_altimeter", "Destination altimeter", "Dest. altimeter", Stage::Descent,
                     std::format("Passes at {} s or less.", kDestinationBaroLateS)},
                {"destination_baro_late_s"}, [&] {
                const int v = at("destination_baro_late_s");
                return std::pair{v <= kDestinationBaroLateS, v == 0 ? std::string("Set by the transition level")
                                                                    : duration(v) + " after the transition level"};
            });
        }
        add(s, {"landing_lights", "Landing lights below 10,000 ft", "Landing lights <10,000", Stage::Descent,
                 "Passes when on from a minute after 10,000 ft."},
            {"landing_lights_off_s"}, [&] { return offFor("landing_lights_off_s"); });
        add(s, {"stable", "Stable at 1,000 ft", "Stable at 1,000 ft", Stage::Arrival, stableRule()},
            {"stable_gear_down", "stable_landing_flaps", "stable_sink_fpm", "stable_vref_offset_kt", "stable_lined_up"},
            [&] { return stable(); });
        add(s, {"strobes_off", "Strobes off after landing", "Strobes off", Stage::Arrival,
                 std::format("Passes at {} s or less.", kStrobesOffS)},
            {"strobes_on_after_landing_s"}, [&] {
            const int v = at("strobes_on_after_landing_s");
            return std::pair{v <= kStrobesOffS,
                             v == 0 ? std::string("Off before the taxi") : "Off " + duration(v) + " into the taxi"};
        });
        add(s, {"apu_off", "APU off by the transition altitude", "APU off by TA", Stage::Climb,
                 "Passes when off by the transition altitude."},
            {"apu_on_after_transition_s"}, [&] {
            const int v = at("apu_on_after_transition_s");
            return std::pair{v == 0, v == 0 ? std::string("Off by the transition altitude")
                                            : duration(v) + " after the transition altitude"};
        });
        add(s, {"apu_gate", "APU on at the gate", "APU on at the gate", Stage::Arrival,
                 std::format("Passes when on by engine shutdown; a miss costs {} points.", -kApuGatePoints)},
            {"apu_on_at_shutdown"}, [&] {
            const bool on = at("apu_on_at_shutdown") == 1;
            return std::pair{on, std::string(on ? "Switched on by engine shutdown" : "Not switched on by engine shutdown")};
        }, kApuGatePoints);
        landing(s);
        int score = 100 + s.landingPoints;
        for (const auto& c : s.checks) score += c.points;
        s.score = std::max(0, score);
        return s;
    }

private:
    using Judge = std::function<std::pair<bool, std::string>()>;

    bool has(const char* part) const { return values_.contains(part); }
    int at(const char* part) const { return values_.at(part); }

    // A check is not checked when none of its parts was measured; its detail is the first part's reason.
    // A check whose parts are neither measured nor skipped was added after the flight was measured (stored rows are
    // never rewritten, D-160).
    struct Names {
        const char* id;
        const char* label;
        const char* shortLabel;
        Stage stage;
        std::string rule;
    };

    void add(ScoredFlight& s, const Names& n, std::initializer_list<const char*> parts, const Judge& judge,
             int missedPoints = kMissedPoints) {
        CheckOutcome c;
        c.id = n.id;
        c.label = n.label;
        c.shortLabel = n.shortLabel;
        c.stage = n.stage;
        c.rule = n.rule;
        const bool any = std::any_of(parts.begin(), parts.end(), [&](const char* p) { return has(p); });
        if (!any) {
            const auto it = skips_.find(*parts.begin());
            c.detail = it == skips_.end() ? std::string("Not measured on this flight") : reasonText(it->second);
        } else {
            const auto [passed, detail] = judge();
            c.state = passed ? CheckState::Passed : CheckState::Missed;
            c.detail = detail;
            c.points = passed ? 0 : missedPoints;
        }
        s.checks.push_back(std::move(c));
    }

    std::pair<bool, std::string> offFor(const char* part) const {
        const int v = at(part);
        return {v == 0, v == 0 ? std::string("On throughout") : "Off for " + duration(v)};
    }

    std::pair<bool, std::string> baro(const char* part) const {
        const int v = at(part);
        return {v <= kBaroOffTenths, hpaOff(v)};
    }

    std::pair<bool, std::string> takeoffLights() const {
        const bool strobes = !has("takeoff_strobes") || at("takeoff_strobes") == 1;
        const bool lights = !has("takeoff_landing_lights") || at("takeoff_landing_lights") == 1;
        std::string detail;
        if (strobes && lights) detail = "Strobes and landing lights on";
        else if (!strobes && !lights) detail = "Strobes and landing lights off";
        else detail = strobes ? "Landing lights off" : "Strobes off";
        return {strobes && lights, detail};
    }

    std::pair<bool, std::string> stable() const {
        bool ok = true;
        std::vector<std::string> parts;
        if (has("stable_gear_down")) {
            const bool down = at("stable_gear_down") == 1;
            ok &= down;
            parts.push_back(down ? "gear down" : "gear up");
        }
        if (has("stable_landing_flaps")) {
            const bool flaps = at("stable_landing_flaps") == 1;
            ok &= flaps;
            parts.push_back(flaps ? "landing flaps" : "not landing flaps");
        }
        if (has("stable_sink_fpm")) {
            ok &= at("stable_sink_fpm") <= kStableSinkFpm;
            parts.push_back(thousands(at("stable_sink_fpm")) + " fpm");
        }
        if (has("stable_vref_offset_kt")) {
            const int v = at("stable_vref_offset_kt");
            ok &= v >= kStableVrefBelowKt && v <= kStableVrefAboveKt;
            parts.push_back(std::format("VREF {}{}", v >= 0 ? "+" : "", v));
        }
        if (has("stable_lined_up")) {
            const bool lined = at("stable_lined_up") == 1;
            ok &= lined;
            parts.push_back(lined ? "lined up" : "not lined up");
        }
        std::string detail;
        for (const auto& p : parts) detail += (detail.empty() ? "" : ", ") + p;
        return {ok, detail};
    }

    void landing(ScoredFlight& s) const {
        if (!m_.landing) return;
        const LandingFacts& f = *m_.landing;
        s.crosswindKt = crosswindKt(f);
        const int stars = landingStars(f, m_.family);
        s.stars = stars;
        s.landingPoints = kLandingPoints[stars];
    }

    const FlightMeasurements& m_;
    std::map<std::string, int, std::less<>> values_;
    std::map<std::string, std::string, std::less<>> skips_;
};

std::optional<double> mean(const std::vector<double>& v) {
    if (v.empty()) return std::nullopt;
    double sum = 0;
    for (double x : v) sum += x;
    return sum / static_cast<double>(v.size());
}

}  // namespace

ScoredFlight scoreFlight(const FlightMeasurements& m) { return Scorer(m).run(); }

Averages averages(const std::vector<ScoredFlight>& newestFirst) {
    std::vector<double> scores, scores10, stars, stars10;
    for (std::size_t i = 0; i < newestFirst.size(); ++i) {
        const ScoredFlight& f = newestFirst[i];
        scores.push_back(f.score);
        if (i < 10) scores10.push_back(f.score);
        if (f.stars) {
            stars.push_back(*f.stars);
            if (i < 10) stars10.push_back(*f.stars);
        }
    }
    return {mean(scores), mean(scores10), mean(stars), mean(stars10)};
}

std::optional<int> pitchUpTenths(const LandingFacts& f) {
    if (!f.simPitchTenths) return std::nullopt;
    return kSimPitchNoseUp * *f.simPitchTenths;
}

std::string starsText(int stars) {
    std::string out;
    for (int i = 0; i < 5; ++i) out += i < stars ? "★" : "☆";
    return out;
}

int landingStars(const LandingFacts& f, Family family) {
    int stars = 0;
    for (int i = 0; i < 5; ++i) {
        if (f.vsFpm <= kStarBandsFpm[i]) {
            stars = 5 - i;
            break;
        }
    }
    if (crosswindKt(f) >= kCrosswindKt) stars = std::min(5, stars + 1);
    stars -= f.bounces;
    if (f.bankTenths && std::abs(*f.bankTenths) > kBankTenths) --stars;
    const int pitchMax = family == Family::B777 ? kPitchMaxTenths777 : kPitchMaxTenths737;
    if (const auto pitch = pitchUpTenths(f); pitch && (*pitch < 0 || *pitch > pitchMax)) --stars;
    if (f.vrefKt && std::abs(f.iasKt - *f.vrefKt) > kVrefSpreadKt) --stars;
    if (f.gHundredths >= kGCapOne) stars = std::min(stars, 1);
    else if (f.gHundredths >= kGCapTwo) stars = std::min(stars, 2);
    return std::clamp(stars, 0, 5);
}

namespace {

constexpr const char* kMinus = "−";

// "one" to "fourteen" (there are fourteen checks), then digits.
std::string countWord(int n) {
    static constexpr const char* kWords[] = {"no",    "one",   "two",    "three",  "four",
                                             "five",  "six",   "seven",  "eight",  "nine",
                                             "ten",   "eleven", "twelve", "thirteen", "fourteen"};
    return n >= 0 && n < static_cast<int>(std::size(kWords)) ? kWords[n] : std::to_string(n);
}

// The stars from the sink rate alone (the first rule, D-158).
int sinkStars(int vsFpm) {
    for (int i = 0; i < 5; ++i) {
        if (vsFpm <= kStarBandsFpm[i]) return 5 - i;
    }
    return 0;
}

std::string decimal(double v) {
    std::string s = std::format("{:.1f}", v);
    if (s.ends_with(".0")) s.resize(s.size() - 2);
    return s;
}

}  // namespace

std::string scoreBreakdown(const ScoredFlight& s) {
    int missed = 0, missedPoints = 0;
    for (const CheckOutcome& c : s.checks) {
        if (c.state != CheckState::Missed) continue;
        ++missed;
        missedPoints += c.points;
    }
    std::string out = "100";
    if (missed == 0 && s.stars && s.landingPoints == 0) return out + ": no missed checks and a ★5 landing";
    if (missed == 0 && !s.stars) return out + ": no missed checks; no landing logged";
    if (missed > 0) {
        out += std::format(" {} {} for {} missed check{}", kMinus, -missedPoints, countWord(missed),
                           missed == 1 ? "" : "s");
    }
    if (s.stars && s.landingPoints < 0) {
        out += std::format(" {} {} for a ★{} landing", kMinus, -s.landingPoints, *s.stars);
    }
    if (!s.stars) out += "; no landing logged";
    if (100 + missedPoints + s.landingPoints < 0) out += " (never below 0)";
    return out;
}

std::string nextStarText(const LandingFacts& f, Family family) {
    const int stars = landingStars(f, family);
    if (stars == 5) return "Top marks.";
    std::vector<std::string> sentences;
    const int fromSink = sinkStars(f.vsFpm);
    if (fromSink < 5) {
        std::string bands;
        for (int star = 5; star > fromSink; --star) {
            const int fpm = kStarBandsFpm[5 - star];
            bands += bands.empty() ? std::format("★{} needs {} fpm or less", star, fpm)
                                   : std::format(", ★{} {} or less", star, fpm);
        }
        sentences.push_back(bands + ".");
    }
    std::vector<std::string> others;
    int beforeCap = fromSink;
    if (crosswindKt(f) >= kCrosswindKt && fromSink < 5) {
        others.push_back(std::format("{} kt of crosswind gave a star back.", kCrosswindKt));
        ++beforeCap;
    }
    if (f.bounces == 1) others.push_back("A bounce took a star off.");
    if (f.bounces > 1) others.push_back(std::format("{} bounces took {} stars off.", f.bounces, f.bounces));
    beforeCap -= f.bounces;
    if (f.bankTenths && std::abs(*f.bankTenths) > kBankTenths) {
        others.push_back(std::format("Bank above {}° took a star off.", decimal(kBankTenths / 10.0)));
        --beforeCap;
    }
    const int pitchMax = family == Family::B777 ? kPitchMaxTenths777 : kPitchMaxTenths737;
    if (const auto pitch = pitchUpTenths(f); pitch && (*pitch < 0 || *pitch > pitchMax)) {
        others.push_back(std::format("Pitch outside 0–{}° took a star off.", decimal(pitchMax / 10.0)));
        --beforeCap;
    }
    if (f.vrefKt && std::abs(f.iasKt - *f.vrefKt) > kVrefSpreadKt) {
        others.push_back(std::format("Speed outside VREF ±{} kt took a star off.", kVrefSpreadKt));
        --beforeCap;
    }
    if (std::clamp(beforeCap, 0, 5) > stars) {  // the G cap cut it
        others.push_back(f.gHundredths >= kGCapOne ? "2.0 G or more capped it at ★1."
                                                   : "1.7 G or more capped it at ★2.");
    }
    if (others.empty()) others.push_back("Nothing else took a star off.");
    sentences.insert(sentences.end(), others.begin(), others.end());
    std::string out;
    for (const std::string& s : sentences) out += (out.empty() ? "" : " ") + s;
    return out;
}

std::string touchdownLine(const LandingFacts& f) {
    static constexpr const char* kWords[] = {"Very hard", "Very hard", "Hard", "Firm", "Soft", "Smooth"};
    std::string out = kWords[std::max(0, sinkStars(f.vsFpm))];
    // Below 1 m either way reads as on the centreline.
    if (f.touchdownOffCentrelineDm) {
        const int dm = *f.touchdownOffCentrelineDm;
        out += std::abs(dm) < 10 ? std::string(", on the centreline")
                                 : std::format(", {} m {} of the centreline", decimal(std::abs(dm) / 10.0),
                                               dm < 0 ? "left" : "right");
    } else if (f.offCentrelineDm) {
        out += std::abs(*f.offCentrelineDm) < 10
                   ? std::string(", on the centreline")
                   : std::format(", {} m off the centreline", decimal(std::abs(*f.offCentrelineDm) / 10.0));
    }
    if (f.pastThresholdM) out += ", " + thresholdDistanceText(*f.pastThresholdM);
    return out;
}

std::string thresholdDistanceText(int pastThresholdM) {
    const long ft = std::lround(pastThresholdM * 3.28084 / 10.0) * 10;
    if (ft == 0) return "at the threshold";
    return ft > 0 ? std::format("{} ft past the threshold", thousands(static_cast<int>(ft)))
                  : std::format("{} ft short of the threshold", thousands(static_cast<int>(-ft)));
}

}  // namespace blocktime
