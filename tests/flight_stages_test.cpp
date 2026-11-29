// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The six stages of design.md §13.5, built from the recorder's flight events (D-128).

#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "flight_stages.h"

using namespace blocktime;
using nlohmann::json;

namespace {

std::string at(const std::string& hms) { return "2026-11-23T" + hms + ".000Z"; }

void phase(FlightStages& s, const std::string& p, const std::string& hms, int alt = 0, bool fl = false) {
    s.onEvent("phase_changed", {{"phase", p}, {"time", at(hms)}, {"alt_ft", alt}, {"flight_level", fl}});
}

std::vector<std::string> texts(const StageView& v) {
    std::vector<std::string> out;
    for (const auto& l : v.lines) out.push_back(l.text);
    return out;
}

}  // namespace

TEST(FlightStages, SixStagesBeforeAnything) {
    FlightStages s;
    const auto v = s.view();
    ASSERT_EQ(v.size(), 6u);
    const std::vector<std::string> names{"Pre-Flight", "Departure", "Climb", "Cruise", "Descent", "Arrival"};
    for (std::size_t i = 0; i < 6; ++i) {
        EXPECT_EQ(v[i].name, names[i]);
        EXPECT_TRUE(v[i].lines.empty());
    }
    EXPECT_EQ(v[0].state, StageState::Current);
    EXPECT_EQ(v[1].state, StageState::Upcoming);
    EXPECT_EQ(s.phaseLabel(), "");
}

TEST(FlightStages, ADepartureInOrder) {
    FlightStages s;
    phase(s, "pushback", "22:51:08", 25);
    phase(s, "taxi_out", "22:54:17", 25);
    phase(s, "takeoff", "22:56:08", 25);
    s.onEvent("liftoff", {{"time", at("22:56:32")}, {"runway", "14R"}, {"airport", "KBFI"}});
    phase(s, "climb", "22:56:51", 1100);
    const auto v = s.view();
    EXPECT_EQ(v[0].state, StageState::Done);
    EXPECT_EQ(v[1].state, StageState::Done);
    EXPECT_EQ(v[2].state, StageState::Current);
    EXPECT_EQ(texts(v[1]), (std::vector<std::string>{"Pushback", "Taxiing to runway", "Takeoff roll", "Takeoff"}));
    EXPECT_EQ(v[1].lines[0].start, "10:51 PM");
    EXPECT_EQ(v[1].lines[0].end, "10:54 PM");
    EXPECT_EQ(v[1].lines[2].end, "10:56 PM");  // the roll ends at liftoff
    EXPECT_FALSE(v[1].lines[2].running);
    EXPECT_EQ(v[1].lines[3].end, "");  // an instant
    EXPECT_EQ(texts(v[2]), (std::vector<std::string>{"Departed runway 14R"}));
}

TEST(FlightStages, LevelOffTextUsesTheEndedAltitude) {
    FlightStages s;
    phase(s, "descent", "01:00:00", 30000, true);
    phase(s, "approach", "01:18:19", 9700);
    s.onEvent("level_off", {{"phase", "approach"}, {"time", at("01:25:02")}, {"alt_ft", 3100}, {"flight_level", false}});
    EXPECT_EQ(s.view()[4].lines.back().text, "Level at 3,100 ft");
    EXPECT_TRUE(s.view()[4].lines.back().running);
    EXPECT_EQ(s.phaseLabel(), "Approach — level at 3,100 ft");
    s.onEvent("level_off_ended",
              {{"phase", "approach"}, {"time", at("01:26:25")}, {"alt_ft", 3000}, {"flight_level", false}});
    const auto line = s.view()[4].lines.back();
    EXPECT_EQ(line.text, "Level at 3,000 ft");
    EXPECT_EQ(line.start, "1:25 AM");
    EXPECT_EQ(line.end, "1:26 AM");
    EXPECT_FALSE(line.running);
    EXPECT_EQ(s.phaseLabel(), "Approach");
}

TEST(FlightStages, FlightLevels) {
    FlightStages s;
    phase(s, "cruise", "00:23:12", 39000, true);
    EXPECT_EQ(texts(s.view()[3]), (std::vector<std::string>{"Cruising at FL390"}));
    s.onEvent("step_climb", {{"time", at("01:00:00")}, {"from_ft", 39000}, {"flight_level", true}});
    EXPECT_EQ(s.phaseLabel(), "Cruise — step climb");
    s.onEvent("step_climb_ended", {{"time", at("01:03:00")}, {"alt_ft", 41000}, {"flight_level", true}});
    const auto v = s.view()[3];
    EXPECT_EQ(texts(v), (std::vector<std::string>{"Cruising at FL390", "Step climb to FL410", "Cruising at FL410"}));
    EXPECT_EQ(v.lines[0].end, "1:00 AM");
    EXPECT_TRUE(v.lines[2].running);
}

TEST(FlightStages, StepDownReadsDescended) {
    FlightStages s;
    phase(s, "cruise", "00:23:12", 39000, true);
    s.onEvent("step_climb", {{"time", at("01:00:00")}, {"from_ft", 39000}, {"flight_level", true}});
    s.onEvent("step_climb_ended", {{"time", at("01:03:00")}, {"alt_ft", 37000}, {"flight_level", true}});
    EXPECT_EQ(s.view()[3].lines[1].text, "Descended to FL370");
}

TEST(FlightStages, LandedWithoutARunway) {
    FlightStages s;
    phase(s, "approach", "23:12:34", 9000);
    s.onEvent("touchdown", {{"time", at("23:27:16")}, {"vs_fpm", -142.0}, {"g", 1.21}});
    phase(s, "landing", "23:27:16", 27);
    // Arrival starts at touchdown (D-184): the landing is its first line.
    EXPECT_EQ(texts(s.view()[4]), std::vector<std::string>{"Approach"});
    EXPECT_EQ(s.view()[4].lines[0].end, "11:27 PM");
    EXPECT_EQ(texts(s.view()[5]), std::vector<std::string>{"Landed, −142 fpm"});
    EXPECT_EQ(s.view()[4].state, StageState::Done);
    EXPECT_EQ(s.view()[5].state, StageState::Current);
}

TEST(FlightStages, LandedThenRunwayUpdatesTheLine) {
    FlightStages s;
    phase(s, "approach", "23:12:34", 9000);
    phase(s, "landing", "23:27:16", 27);
    EXPECT_EQ(texts(s.view()[5]).back(), "Landed");  // the touchdown can come a second after the phase
    s.onEvent("touchdown", {{"time", at("23:27:15")}, {"vs_fpm", -142.0}, {"g", 1.21}});
    s.onEvent("landing_runway", {{"runway", "10R"}, {"airport", "KPDX"}});
    phase(s, "taxi_in", "23:27:40", 27);
    EXPECT_EQ(texts(s.view()[5]), (std::vector<std::string>{"Landed on 10R, −142 fpm", "Taxiing to gate"}));
    phase(s, "arrived", "23:30:23", 27);
    EXPECT_EQ(texts(s.view()[5]), (std::vector<std::string>{"Landed on 10R, −142 fpm", "Taxiing to gate", "Parked"}));
    EXPECT_EQ(s.view()[5].lines[1].end, "11:30 PM");
    EXPECT_EQ(s.view()[5].state, StageState::Current);
}

TEST(FlightStages, Markers) {
    FlightStages s;
    phase(s, "climb", "22:56:51", 1100);
    s.onEvent("flight_marker", {{"marker", "above_10000"}, {"time", at("22:59:34")}, {"alt_ft", 10010}});
    s.onEvent("flight_marker", {{"marker", "transition_altitude"}, {"time", at("23:02:20")}, {"alt_ft", 18010}});
    phase(s, "cruise", "23:03:10", 20000, true);
    s.onEvent("flight_marker", {{"marker", "within_200nm"}, {"time", at("23:03:30")}, {"alt_ft", 20000}});
    phase(s, "descent", "23:04:32", 19900, true);
    s.onEvent("flight_marker", {{"marker", "transition_level"}, {"time", at("23:06:33")}, {"alt_ft", 17990}});
    s.onEvent("flight_marker", {{"marker", "below_10000"}, {"time", at("23:11:41")}, {"alt_ft", 9990}});
    s.onEvent("flight_marker", {{"marker", "final_approach"}, {"time", at("23:25:36")}, {"alt_ft", 990}});
    const auto v = s.view();
    EXPECT_EQ(texts(v[2]), (std::vector<std::string>{"Above 10,000 ft", "Passed transition altitude"}));
    EXPECT_EQ(texts(v[3]), (std::vector<std::string>{"Cruising at FL200", "Within 200 nm of destination"}));
    EXPECT_EQ(texts(v[4]), (std::vector<std::string>{"Top of descent", "Passed transition level", "Below 10,000 ft",
                                                     "Short final"}));  // D-149
}

TEST(FlightStages, LinesSortByTimeWithinAStage) {
    FlightStages s;
    phase(s, "climb", "22:56:51", 1100);
    s.onEvent("flight_marker", {{"marker", "above_10000"}, {"time", at("22:59:34")}, {"alt_ft", 10010}});
    // A level-off is confirmed 20 s after it began, so it can arrive after a later marker.
    s.onEvent("level_off", {{"phase", "climb"}, {"time", at("22:57:15")}, {"alt_ft", 2000}, {"flight_level", false}});
    EXPECT_EQ(texts(s.view()[2]), (std::vector<std::string>{"Level at 2,000 ft", "Above 10,000 ft"}));
}

TEST(FlightStages, PhaseLabels) {
    FlightStages s;
    phase(s, "taxi_out", "22:54:17");
    EXPECT_EQ(s.phaseLabel(), "Taxi out");
    phase(s, "climb", "22:56:51", 1100);
    s.onEvent("level_off", {{"phase", "climb"}, {"time", at("23:00:05")}, {"alt_ft", 11000}, {"flight_level", false}});
    EXPECT_EQ(s.phaseLabel(), "Climb — level at 11,000 ft");
    phase(s, "go_around", "23:30:00", 800);
    EXPECT_EQ(s.phaseLabel(), "Go-around");
}

TEST(FlightStages, RunningLinesHaveNoEnd) {
    FlightStages s;
    phase(s, "pushback", "22:51:08", 25);
    const auto line = s.view()[1].lines[0];
    EXPECT_TRUE(line.running);
    EXPECT_EQ(line.end, "");
}

TEST(FlightStages, ShowNextLegStartsOver) {
    FlightStages s;
    phase(s, "pushback", "22:51:08", 25);
    s.showNextLeg();
    EXPECT_TRUE(s.view()[1].lines.empty());
    EXPECT_EQ(s.view()[0].state, StageState::Current);
    EXPECT_FALSE(s.showingFlight());
}

// --- GSX services and the shutdown checklist (milestone 8, D-134..D-136, D-138) ---------------------------------

namespace {

void gsx(FlightStages& s, const std::string& service, const std::string& state, const std::string& hms) {
    s.onEvent("gsx_service", {{"service", service}, {"state", state}, {"time", at(hms)}});
}
void block(FlightStages& s, const std::string& type, const std::string& hms) {
    s.onEvent(type, {{"flight_id", "F1"}, {"time", at(hms)}});
}
// Block out to arrived, with no GSX.
void flyTo(FlightStages& s, const std::string& inHms) {
    block(s, "block_out", "10:00:00");
    phase(s, "pushback", "10:00:00", 25);
    phase(s, "taxi_out", "10:03:00", 25);
    block(s, "block_in", inHms);
    phase(s, "arrived", inHms, 25);
}
std::vector<std::string> checkTexts(const StageLine& l) {
    std::vector<std::string> out;
    for (const auto& c : l.checks) out.push_back(c.text);
    return out;
}

}  // namespace

TEST(FlightStages, NextLegServicesShowBeforeBlockOut) {
    FlightStages s;
    gsx(s, "refuelling", "performing", "09:30:00");
    const auto v = s.view();
    EXPECT_EQ(v[0].state, StageState::Current);
    ASSERT_EQ(v[0].lines.size(), 1u);
    EXPECT_EQ(v[0].lines[0].text, "Refueling");
    EXPECT_TRUE(v[0].lines[0].running);
    EXPECT_EQ(v[0].lines[0].start, "9:30 AM");
    EXPECT_TRUE(s.hasNextLegServices());
    EXPECT_FALSE(s.showingFlight());
}

TEST(FlightStages, DepartedServicesKeptAfterBlockOut) {
    FlightStages s;
    gsx(s, "refuelling", "performing", "09:30:00");
    gsx(s, "refuelling", "completed", "09:40:00");
    block(s, "block_out", "10:00:00");
    phase(s, "pushback", "10:00:00", 25);
    const auto v = s.view();
    EXPECT_EQ(v[0].state, StageState::Done);
    ASSERT_EQ(v[0].lines.size(), 1u);
    EXPECT_EQ(v[0].lines[0].text, "Refueling");
    EXPECT_EQ(v[0].lines[0].start, "9:30 AM");
    EXPECT_EQ(v[0].lines[0].end, "9:40 AM");
    EXPECT_EQ(texts(v[1]), std::vector<std::string>{"Pushback"});
    EXPECT_TRUE(s.showingFlight());
    EXPECT_FALSE(s.hasNextLegServices());
}

TEST(FlightStages, NoServicesPreDepartureEmptyAndDone) {
    FlightStages s;
    block(s, "block_out", "10:00:00");
    phase(s, "pushback", "10:00:00", 25);
    const auto v = s.view();
    EXPECT_EQ(v[0].state, StageState::Done);
    EXPECT_TRUE(v[0].lines.empty());
}

TEST(FlightStages, PushbackByGsxLabel) {
    FlightStages s;
    gsx(s, "pushback", "performing", "09:59:50");
    block(s, "block_out", "10:00:00");
    phase(s, "pushback", "10:00:00", 25);
    EXPECT_EQ(texts(s.view()[1]), std::vector<std::string>{"Pushback (GSX)"});
}

TEST(FlightStages, DeboardingAndReadyOnCompletion) {
    FlightStages s;
    flyTo(s, "12:00:00");
    gsx(s, "deboarding", "performing", "12:02:00");
    gsx(s, "deboarding", "completed", "12:08:00");
    const auto v = s.view();
    EXPECT_EQ(texts(v[5]),
              (std::vector<std::string>{"Parked", "Deboarding", "Ready for shutdown or turnaround"}));
    const StageLine& ready = v[5].lines[2];
    EXPECT_EQ(ready.start, "12:08 PM");
    EXPECT_EQ(checkTexts(ready), (std::vector<std::string>{"Engines off", "Parking brake set", "Deboarding complete",
                                                            "Beacon off", "Strobes off"}));
    EXPECT_TRUE(ready.checks[2].done);
    EXPECT_EQ(v[5].lines[1].end, "12:08 PM");
}

TEST(FlightStages, ReadyOnChecksWithoutGsx) {
    FlightStages s;
    flyTo(s, "12:00:00");
    EXPECT_TRUE(s.onShutdownChecks({true, true, true, true}, at("12:03:00")));
    const auto v = s.view();
    ASSERT_EQ(texts(v[5]), (std::vector<std::string>{"Parked", "Ready for shutdown or turnaround"}));
    EXPECT_EQ(v[5].lines[1].start, "12:03 PM");
    EXPECT_EQ(checkTexts(v[5].lines[1]),
              (std::vector<std::string>{"Engines off", "Parking brake set", "Beacon off", "Strobes off"}));
    for (const auto& c : v[5].lines[1].checks) EXPECT_TRUE(c.done);
}

TEST(FlightStages, ChecksNotAllPassedNoReady) {
    FlightStages s;
    flyTo(s, "12:00:00");
    s.onShutdownChecks({true, true, false, true}, at("12:03:00"));
    EXPECT_EQ(texts(s.view()[5]), std::vector<std::string>{"Parked"});
}

TEST(FlightStages, ReadyWaitsForRunningDeboarding) {
    FlightStages s;
    flyTo(s, "12:00:00");
    gsx(s, "deboarding", "performing", "12:02:00");
    s.onShutdownChecks({true, true, true, true}, at("12:03:00"));
    EXPECT_EQ(texts(s.view()[5]), (std::vector<std::string>{"Parked", "Deboarding"}));
    gsx(s, "deboarding", "completed", "12:08:00");
    EXPECT_EQ(texts(s.view()[5]),
              (std::vector<std::string>{"Parked", "Deboarding", "Ready for shutdown or turnaround"}));
}

TEST(FlightStages, LateDeboardingMovesReady) {
    FlightStages s;
    flyTo(s, "12:00:00");
    // Dave shuts down and turns the beacon off first, then calls GSX deboarding.
    EXPECT_TRUE(s.onShutdownChecks({true, true, true, true}, at("12:03:00")));
    EXPECT_EQ(s.view()[5].lines.back().text, "Ready for shutdown or turnaround");
    gsx(s, "deboarding", "performing", "12:05:00");
    EXPECT_EQ(texts(s.view()[5]), (std::vector<std::string>{"Parked", "Deboarding"}));
    gsx(s, "deboarding", "completed", "12:10:00");
    const auto v = s.view();
    ASSERT_EQ(texts(v[5]), (std::vector<std::string>{"Parked", "Deboarding", "Ready for shutdown or turnaround"}));
    EXPECT_EQ(v[5].lines[2].start, "12:10 PM");
    EXPECT_TRUE(v[5].lines[2].checks[2].done);  // Deboarding complete
}

TEST(FlightStages, ChecksUpdateLive) {
    FlightStages s;
    flyTo(s, "12:00:00");
    gsx(s, "deboarding", "performing", "12:02:00");
    s.onShutdownChecks({true, true, false, true}, at("12:03:00"));
    gsx(s, "deboarding", "completed", "12:08:00");
    EXPECT_FALSE(s.view()[5].lines[2].checks[3].done);  // beacon still on
    EXPECT_TRUE(s.onShutdownChecks({true, true, true, true}, at("12:09:00")));
    EXPECT_TRUE(s.view()[5].lines[2].checks[3].done);
    EXPECT_FALSE(s.onShutdownChecks({true, true, true, true}, at("12:10:00")));
}

TEST(FlightStages, ChecksBeforeBlockInChangeNothing) {
    FlightStages s;
    block(s, "block_out", "10:00:00");
    phase(s, "pushback", "10:00:00", 25);
    EXPECT_FALSE(s.onShutdownChecks({true, true, true, true}, at("10:01:00")));
    EXPECT_TRUE(s.view()[5].lines.empty());
}

TEST(FlightStages, ShowNextLegDropsTheFlight) {
    FlightStages s;
    flyTo(s, "12:00:00");
    gsx(s, "catering", "performing", "12:05:00");
    gsx(s, "catering", "completed", "12:15:00");
    EXPECT_TRUE(s.view()[0].lines.empty());  // still the last flight's view: it had no pre-departure services
    s.showNextLeg();
    const auto v = s.view();
    for (int i = 1; i < 6; ++i) EXPECT_TRUE(v[static_cast<std::size_t>(i)].lines.empty());
    EXPECT_EQ(v[0].state, StageState::Current);
    EXPECT_EQ(texts(v[0]), std::vector<std::string>{"Catering"});
    EXPECT_EQ(s.phaseLabel(), "");
    EXPECT_FALSE(s.onShutdownChecks({true, true, true, true}, at("12:20:00")));
}

TEST(FlightStages, AbandonedLineDisappears) {
    FlightStages s;
    gsx(s, "catering", "performing", "09:30:00");
    gsx(s, "catering", "bypassed", "09:31:00");
    EXPECT_TRUE(s.view()[0].lines.empty());
}

TEST(FlightStages, InterruptedShowsTheNextLeg) {
    FlightStages s;
    block(s, "block_out", "10:00:00");
    phase(s, "pushback", "10:00:00", 25);
    block(s, "flight_interrupted", "10:05:00");
    EXPECT_FALSE(s.showingFlight());
    EXPECT_TRUE(s.view()[1].lines.empty());
}

TEST(FlightStages, BlockOutStartsAFreshFlight) {
    FlightStages s;
    flyTo(s, "12:00:00");
    block(s, "block_out", "13:00:00");
    EXPECT_TRUE(s.view()[5].lines.empty());
    EXPECT_TRUE(s.view()[1].lines.empty());
}

// ---- Milestone 9: the parked spot, the arrival gate, Final approach and Short final (D-147..D-149) --------------

namespace {

json gate(const std::string& result, const std::string& reason = "preferred") {
    return {{"time", at("19:10:00")}, {"icao", "KLAS"}, {"runway", "26L"}, {"si_gate", "Terminal 3 Gate E7A"},
            {"gate", result == "none_fits" ? "" : "Gate E9"}, {"reason", reason}, {"sent", true},
            {"result", result}, {"si_parking", ""}, {"error", ""}};
}

std::string gateLine(const json& event) {
    FlightStages s;
    phase(s, "cruise", "19:00:00", 35000, true);
    s.onEvent("arrival_gate", event);
    const auto lines = texts(s.view()[3]);
    return lines.size() == 2 ? lines[1] : "(no line)";
}

}  // namespace

TEST(FlightStages, ParkedAtSpot) {
    FlightStages s;
    phase(s, "taxi_in", "23:27:40", 27);
    s.onEvent("block_in", {{"flight_id", "x"}, {"time", at("23:30:23")}, {"parking", "Gate D14"}});
    phase(s, "arrived", "23:30:23", 27);
    EXPECT_EQ(texts(s.view()[5]).back(), "Parked at Gate D14");

    FlightStages t;
    phase(t, "taxi_in", "23:27:40", 27);
    t.onEvent("block_in", {{"flight_id", "x"}, {"time", at("23:30:23")}, {"parking", ""}});
    phase(t, "arrived", "23:30:23", 27);
    EXPECT_EQ(texts(t.view()[5]).back(), "Parked");
}

TEST(FlightStages, ArrivalGateLines) {
    EXPECT_EQ(gateLine(gate("kept", "")), "Arrival gate: SayIntentions' Terminal 3 Gate E7A");
    EXPECT_EQ(gateLine(gate("assigned", "preferred")), "Arrival gate: Gate E9 (preferred)");
    EXPECT_EQ(gateLine(gate("assigned", "larger")), "Arrival gate: Gate E9 (SayIntentions' was too small)");
    EXPECT_EQ(gateLine(gate("ignored", "preferred")),
              "Arrival gate: SayIntentions' Terminal 3 Gate E7A (it didn't take Gate E9)");
    EXPECT_EQ(gateLine(gate("unconfirmed", "preferred")), "Arrival gate: Gate E9 (not confirmed)");
    EXPECT_EQ(gateLine(gate("unknown_gate")),
              "Arrival gate: SayIntentions' Terminal 3 Gate E7A (it doesn't know Gate E9)");
    EXPECT_EQ(gateLine(gate("error")), "Arrival gate: SayIntentions' Terminal 3 Gate E7A (assignGate failed)");
    EXPECT_EQ(gateLine(gate("none_fits", "none_fits")),
              "Arrival gate: SayIntentions' Terminal 3 Gate E7A (no spot fits)");
}

TEST(FlightStages, LinedUpLine) {
    FlightStages s;
    phase(s, "approach", "19:40:00", 6000);
    s.onEvent("lined_up", {{"time", at("19:44:10")}, {"runway", "26L"}, {"alt_ft", 3100}, {"distance_nm", 9.6}});
    const auto v = s.view()[4];
    ASSERT_EQ(texts(v), (std::vector<std::string>{"Approach", "Final approach, runway 26L"}));
    EXPECT_EQ(v.lines[1].start, "7:44 PM");
    EXPECT_EQ(v.lines[1].end, "");
}

TEST(FlightStages, ShortFinalAtThousandFeet) {
    FlightStages s;
    phase(s, "approach", "19:40:00", 6000);
    s.onEvent("lined_up", {{"time", at("19:44:10")}, {"runway", "26L"}, {"alt_ft", 3100}, {"distance_nm", 9.6}});
    s.onEvent("flight_marker", {{"marker", "final_approach"}, {"time", at("19:47:30")}, {"alt_ft", 3150}});
    s.onEvent("touchdown", {{"time", at("19:48:40")}, {"vs_fpm", -120.0}, {"g", 1.1}});
    const auto v = s.view()[4];
    ASSERT_EQ(texts(v), (std::vector<std::string>{"Approach", "Final approach, runway 26L", "Short final"}));
    EXPECT_EQ(texts(s.view()[5]), std::vector<std::string>{"Landed, −120 fpm"});  // Arrival from touchdown (D-184)
    EXPECT_EQ(v.lines[1].end, "7:47 PM");
    EXPECT_EQ(v.lines[2].start, "7:47 PM");
    EXPECT_EQ(v.lines[2].end, "7:48 PM");

    FlightStages t;  // no lined_up: Short final alone
    phase(t, "approach", "19:40:00", 6000);
    t.onEvent("flight_marker", {{"marker", "final_approach"}, {"time", at("19:47:30")}, {"alt_ft", 3150}});
    EXPECT_EQ(texts(t.view()[4]), (std::vector<std::string>{"Approach", "Short final"}));
}

TEST(FlightStages, GoAroundClosesFinal) {
    FlightStages s;
    phase(s, "approach", "19:40:00", 6000);
    s.onEvent("lined_up", {{"time", at("19:44:10")}, {"runway", "26L"}, {"alt_ft", 3100}, {"distance_nm", 9.6}});
    s.onEvent("flight_marker", {{"marker", "final_approach"}, {"time", at("19:47:30")}, {"alt_ft", 3150}});
    phase(s, "go_around", "19:48:10", 2700);
    const auto v = s.view()[4];
    EXPECT_EQ(v.lines[2].text, "Short final");
    EXPECT_EQ(v.lines[2].end, "7:48 PM");
}

TEST(FlightStages, SecondApproachAfterGoAround) {
    FlightStages s;
    phase(s, "approach", "19:40:00", 6000);
    s.onEvent("lined_up", {{"time", at("19:44:10")}, {"runway", "26L"}, {"alt_ft", 3100}, {"distance_nm", 9.6}});
    s.onEvent("flight_marker", {{"marker", "final_approach"}, {"time", at("19:47:30")}, {"alt_ft", 3150}});
    phase(s, "go_around", "19:48:10", 2700);
    phase(s, "approach", "19:52:00", 5000);
    s.onEvent("lined_up", {{"time", at("19:58:00")}, {"runway", "26R"}, {"alt_ft", 3000}, {"distance_nm", 9.0}});
    s.onEvent("flight_marker", {{"marker", "final_approach"}, {"time", at("20:01:10")}, {"alt_ft", 3150}});
    s.onEvent("touchdown", {{"time", at("20:02:20")}, {"vs_fpm", -110.0}, {"g", 1.1}});
    EXPECT_EQ(texts(s.view()[4]),
              (std::vector<std::string>{"Approach", "Final approach, runway 26L", "Short final", "Go-around", "Approach",
                                        "Final approach, runway 26R", "Short final"}));
    EXPECT_EQ(texts(s.view()[5]), std::vector<std::string>{"Landed, −110 fpm"});
    EXPECT_EQ(s.view()[4].lines[6].end, "8:02 PM");
}

TEST(FlightStages, BoardingStartedForThePill) {
    FlightStages s;
    gsx(s, "refuelling", "performing", "09:30:00");
    EXPECT_FALSE(s.boardingStarted());
    gsx(s, "boarding", "performing", "09:40:00");
    EXPECT_TRUE(s.boardingStarted());
    gsx(s, "boarding", "completed", "09:55:00");
    EXPECT_TRUE(s.boardingStarted());
    block(s, "block_out", "10:00:00");  // the boarding went with this flight: the next leg hasn't boarded
    EXPECT_FALSE(s.boardingStarted());
}

// D-256 (review): on a flight under 200 nm the marker comes just after liftoff. Its line goes under the stage it came
// in, in words that are true there, and a second one (after a recorder restart) adds nothing.
TEST(FlightStages, Within200NmOnAShortHop) {
    FlightStages s;
    phase(s, "climb", "22:56:51", 1100);
    s.onEvent("flight_marker", {{"marker", "within_200nm"}, {"time", at("22:56:36")}, {"alt_ft", 1300}});
    s.onEvent("flight_marker", {{"marker", "within_200nm"}, {"time", at("22:58:00")}, {"alt_ft", 6000}});
    const auto v = s.view();
    EXPECT_EQ(texts(v[2]), (std::vector<std::string>{"Within 200 nm of destination"}));
    EXPECT_TRUE(texts(v[3]).empty());
}
