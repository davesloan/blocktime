// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The replayer: a flight's log lines as a timeline with the sim's pauses taken out, and a clock (milestone 11,
// docs/replay.md).

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "event_log.h"
#include "flight_replay.h"
#include "log_fixture.h"

using namespace std::chrono;
using namespace blocktime;

namespace {

const std::filesystem::path kStrippedFixtureDir = test::kKlasKsanDir;

std::filesystem::path tempLogDir(const char* name) {
    auto dir = std::filesystem::temp_directory_path() / "blocktime-flight-replay" / name;
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

void touch(const std::filesystem::path& file) { std::ofstream(file) << ""; }

const TimePoint t0 = *parseUtc("2026-11-25T18:20:00.000Z");

LogLine line(milliseconds after, std::string type, nlohmann::json data = nlohmann::json::object()) {
    return {t0 + after, std::move(type), std::move(data)};
}

std::vector<std::int64_t> offsets(const ReplayTimeline& t) {
    std::vector<std::int64_t> out;
    for (const ReplayItem& i : t.items()) out.push_back(i.offsetMs);
    return out;
}

}  // namespace

// Logs are never deleted (D-224); a flight's replay needs its own file (D-237).
TEST(FlightReplay, LogAvailable) {
    const auto dir = tempLogDir("available");
    test::writeFlightFile(
        dir, "2026-11-25T18:20:00Z", 1,
        {R"({"ts":"2026-11-25T18:43:15.064Z","type":"block_out","data":{"flight_id":"2026-11-25T18:43:04.053Z"}})"});
    EXPECT_TRUE(replayLogAvailable(dir, "2026-11-25T18:43:04.053Z"));
    EXPECT_FALSE(replayLogAvailable(dir, "2026-11-24T23:53:16.837Z"));
}

// The in-flight panel's lamps read the cockpit lines, in replays too (D-195).
TEST(FlightReplay, CockpitLinesReachTheBridge) { EXPECT_EQ(replayRoute("cockpit"), ReplayRoute::Flight); }

TEST(FlightReplay, Routes) {
    EXPECT_EQ(replayRoute("telemetry"), ReplayRoute::Sample);
    EXPECT_EQ(replayRoute("block_out"), ReplayRoute::Block);
    EXPECT_EQ(replayRoute("block_in"), ReplayRoute::Block);
    for (const char* t : {"phase_changed", "gsx_service", "atc_exchange", "atis", "arrival_gate", "sim_running",
                          "sim_stopped", "touchdown"}) {
        EXPECT_EQ(replayRoute(t), ReplayRoute::Flight) << t;
    }
    for (const char* t : {"probe_gsx", "pmdg_data", "paused", "unpaused", "sim_disconnected",
                          "airport_runways", "block_out_refused", "telemetry_invalid", "recorder_started", "sim_connected"}) {
        EXPECT_EQ(replayRoute(t), ReplayRoute::Skip) << t;
    }
}

TEST(FlightReplay, OffsetsFromTheFirstLine) {
    const ReplayTimeline t({line(0ms, "telemetry"), line(1s, "telemetry"), line(3s, "telemetry")});
    EXPECT_EQ(offsets(t), (std::vector<std::int64_t>{0, 1000, 3000}));
    EXPECT_EQ(t.durationMs(), 3000);
    EXPECT_TRUE(t.items()[0].data.is_null());  // samples keep only the parsed sample
}

// The minutes at the gate before anything happens are skipped (D-178): the replay starts 15 s before the first event,
// on the last sample before that, so Live opens with the aircraft where it was.
TEST(FlightReplay, StartsFifteenSecondsBeforeTheFirstEvent) {
    const ReplayTimeline t({line(0ms, "telemetry"), line(5min, "telemetry"), line(10min, "telemetry"),
                            line(20min, "gsx_service", {{"service", "refuelling"}, {"state", "requested"}}),
                            line(21min, "telemetry"), line(30min, "block_out", {{"flight_id", "F"}})});
    EXPECT_EQ(offsets(t), (std::vector<std::int64_t>{0, 15'000, 75'000, 615'000}));
    EXPECT_EQ(t.items()[0].ts, t0 + 10min);
    EXPECT_EQ(t.items()[1].route, ReplayRoute::Flight);
    EXPECT_EQ(t.timeAt(0), t0 + 19min + 45s);
    EXPECT_EQ(t.timeAt(15'000), t0 + 20min);
}

// A sample inside the 15 s plays as it came.
TEST(FlightReplay, SampleInsideTheFifteenSecondsPlays) {
    const ReplayTimeline t({line(0ms, "telemetry"), line(10min, "telemetry"),
                            line(10min + 10s, "phase_changed", {{"phase", "taxi_out"}})});
    EXPECT_EQ(offsets(t), (std::vector<std::int64_t>{0, 5'000, 15'000}));
    EXPECT_EQ(t.timeAt(0), t0 + 9min + 55s);
}

// The replay starts at the first line it plays, not at a skipped one (a probe or PMDG line), so it opens on
// something.
TEST(FlightReplay, OffsetsFromTheFirstPlayedLine) {
    const ReplayTimeline t({line(0ms, "probe_facility"), line(900ms, "pmdg_data"), line(2s, "telemetry"),
                            line(3s, "telemetry")});
    EXPECT_EQ(offsets(t), (std::vector<std::int64_t>{0, 1000}));
    EXPECT_EQ(t.timeAt(0), t0 + 2s);
}

// Cockpit lines are state, like samples: they don't move the start 15 s before the first event (D-178), and the
// ones before it are kept at the start, so the lamps open with the cockpit as it was (D-195).
TEST(FlightReplay, CockpitStateBeforeTheLeadInIsKept) {
    const ReplayTimeline t({line(0ms, "cockpit", {{"seat_belts", 2}}), line(1min, "telemetry"),
                            line(9min, "cockpit", {{"seat_belts", 0}}), line(10min, "telemetry"),
                            line(10min + 20s, "phase_changed", {{"phase", "taxi_out"}})});
    EXPECT_EQ(t.timeAt(0), t0 + 10min + 5s);
    ASSERT_EQ(t.items().size(), 4u);
    EXPECT_EQ(t.items()[0].type, "cockpit");
    EXPECT_EQ(t.items()[1].type, "cockpit");
    EXPECT_EQ(t.items()[1].data.value("seat_belts", -1), 0);  // in log order: the latest state wins
    EXPECT_EQ(t.items()[2].route, ReplayRoute::Sample);
    EXPECT_EQ(offsets(t), (std::vector<std::int64_t>{0, 0, 0, 15'000}));
}

TEST(FlightReplay, PausedStretchIsSkipped) {
    const ReplayTimeline t({line(0ms, "telemetry"), line(10s, "paused", {{"flags", 8}}),
                            line(12s, "telemetry"), line(20min, "unpaused"), line(20min + 5s, "telemetry")});
    EXPECT_EQ(offsets(t), (std::vector<std::int64_t>{0, 10000, 15000}));
    EXPECT_EQ(t.timeAt(15000), t0 + 20min + 5s);
    EXPECT_EQ(t.timeAt(14000), t0 + 20min + 4s);
}

TEST(FlightReplay, NestedPausesAreOneStretch) {
    const ReplayTimeline t({line(0ms, "telemetry"), line(10s, "paused", {{"flags", 8}}),
                            line(12s, "paused", {{"flags", 1}}), line(60s, "unpaused"), line(61s, "telemetry")});
    EXPECT_EQ(offsets(t), (std::vector<std::int64_t>{0, 11000}));
}

// After a reconnect the recorder logs no `unpaused` for a pause from before it (sim_connection.cpp resets its flags), so
// a session boundary ends the stretch; otherwise every later line would get the pause's offset.
TEST(FlightReplay, SessionBoundaryEndsAPause) {
    const ReplayTimeline t({line(0ms, "telemetry"), line(10s, "paused", {{"flags", 1}}),
                            line(5min, "sim_connected"), line(5min + 1s, "telemetry"),
                            line(6min, "paused", {{"flags", 8}}), line(7min, "recorder_started"),
                            line(7min + 2s, "telemetry")});
    EXPECT_EQ(offsets(t), (std::vector<std::int64_t>{0, 11000, 72000}));  // 7:02 less 4:50 and 1:00 paused
}

TEST(FlightReplay, OffsetOfPhaseAndTime) {
    const ReplayTimeline t({line(0ms, "telemetry"), line(10min, "block_out", {{"flight_id", "F"}}),
                            line(15min, "phase_changed", {{"phase", "takeoff"}}),
                            line(16min, "phase_changed", {{"phase", "climb"}}), line(50min, "telemetry"),
                            line(70min, "block_in", {{"flight_id", "F"}})});
    // The replay starts 15 s before block out, the first event.
    EXPECT_EQ(t.offsetOf("block_out"), 15'000);
    EXPECT_EQ(t.offsetOf("climb"), 15'000 + 6 * 60'000);
    EXPECT_EQ(t.offsetOf("block_in"), 15'000 + 60 * 60'000);
    EXPECT_EQ(t.offsetOf("0:30"), 15'000 + 30 * 60'000);
    EXPECT_FALSE(t.offsetOf("nonsense"));
    EXPECT_FALSE(t.offsetOf("cruise"));
}

// Dave's KLAS → KSAN leg began 23 minutes after the KSFO → KLAS leg blocked in: the replay starts after that block in,
// not on the previous leg's final approach (its telemetry carries no flight id).
TEST(FlightReplay, StartsAfterThePreviousFlightsBlockIn) {
    const auto dir = tempLogDir("previous");
    test::writeFlightFile(dir, "2026-11-24T23:24:14Z", 1,
                          {R"({"ts":"2026-11-24T23:24:14.000Z","type":"telemetry","data":{"on_ground":true}})",
                           R"({"ts":"2026-11-24T23:30:25.944Z","type":"block_in","data":{"flight_id":"A"}})",
                           R"({"ts":"2026-11-24T23:31:00.000Z","type":"telemetry","data":{"on_ground":true}})",
                           R"({"ts":"2026-11-24T23:53:27.961Z","type":"block_out","data":{"flight_id":"2026-11-24T23:53:16.837Z","time":"2026-11-24T23:53:16.837Z"}})",
                           R"({"ts":"2026-11-25T00:52:00.000Z","type":"block_in","data":{"flight_id":"2026-11-24T23:53:16.837Z","time":"2026-11-25T00:52:00.000Z"}})"});
    const ReplayTimeline t = loadReplay(dir, "2026-11-24T23:53:16.837Z");
    ASSERT_EQ(t.items().size(), 3u);
    EXPECT_EQ(t.items().front().ts, *parseUtc("2026-11-24T23:31:00.000Z"));  // the gate, as the opening sample
    EXPECT_EQ(t.timeAt(0), *parseUtc("2026-11-24T23:53:12.961Z"));          // 15 s before block out
}

// D-236: a flight with a Start Recording marker replays from 30 s before the first real event after it: a GSX request,
// the beacon on, or block out. Doors and other GSX states don't count.
TEST(FlightReplay, StartsThirtySecondsBeforeTheFirstRealEventAfterTheMarker) {
    const ReplayTimeline t({line(0ms, "flight_accepted", {{"planned_flight_id", 1}}),
                            line(1s, "telemetry", {{"on_ground", true}, {"beacon", false}}),
                            line(2min, "gsx_service", {{"service", "boarding"}, {"state", "available"}}),
                            line(3min, "door", {{"open", true}}),
                            line(9min, "telemetry", {{"on_ground", true}, {"beacon", false}}),
                            line(10min, "gsx_service", {{"service", "refuelling"}, {"state", "requested"}}),
                            line(30min, "block_out", {{"flight_id", "F"}})});
    ASSERT_FALSE(t.empty());
    EXPECT_EQ(t.timeAt(0), t0 + 10min - 30s);
    EXPECT_EQ(t.items().front().route, ReplayRoute::Sample);  // the sample at 9 min opens it
}

TEST(FlightReplay, BeaconCountsAsTheFirstRealEvent) {
    const ReplayTimeline t({line(0ms, "flight_accepted", {{"planned_flight_id", 1}}),
                            line(1s, "telemetry", {{"on_ground", true}, {"beacon", false}}),
                            line(5min, "telemetry", {{"on_ground", true}, {"beacon", true}}),
                            line(20min, "block_out", {{"flight_id", "F"}})});
    EXPECT_EQ(t.timeAt(0), t0 + 5min - 30s);
}

// Flights from before 0.18.0 have no marker: D-178's 15 s before the first event stays.
TEST(FlightReplay, WithoutAMarkerFifteenSecondsBeforeTheFirstEvent) {
    const ReplayTimeline t({line(0ms, "telemetry", {{"on_ground", true}}),
                            line(2min, "gsx_service", {{"service", "boarding"}, {"state", "available"}}),
                            line(30min, "block_out", {{"flight_id", "F"}})});
    EXPECT_EQ(t.timeAt(0), t0 + 2min - 15s);
}

// Deboarding before block out is the previous flight's (D-137); on Live it showed on that flight's Arrival.
TEST(FlightReplay, DeboardingBeforeBlockOutIsSkipped) {
    const ReplayTimeline t({line(0ms, "gsx_service", {{"service", "deboarding"}, {"state", "performing"}}),
                            line(1min, "gsx_service", {{"service", "boarding"}, {"state", "performing"}}),
                            line(10min, "block_out", {{"flight_id", "F"}}),
                            line(70min, "gsx_service", {{"service", "deboarding"}, {"state", "performing"}})});
    ASSERT_EQ(t.items().size(), 3u);
    EXPECT_EQ(t.items()[0].data.value("service", ""), "boarding");
    EXPECT_EQ(t.items()[2].data.value("service", ""), "deboarding");
}

TEST(FlightReplay, StrippedFixtureBuildsATimeline) {
    const ReplayTimeline t = loadReplay(kStrippedFixtureDir, "2026-11-24T23:53:16.837Z");
    ASSERT_FALSE(t.empty());
    // 15 s before the GSX refuelling request, the first event after the KSFO → KLAS leg's block in (D-177, D-178).
    EXPECT_EQ(t.timeAt(0), *parseUtc("2026-11-24T23:42:21.929Z"));
    // The cockpit's state comes first (D-195), then the opening sample.
    const auto opening = std::find_if(t.items().begin(), t.items().end(),
                                      [](const ReplayItem& i) { return i.type != "cockpit"; });
    ASSERT_NE(opening, t.items().end());
    EXPECT_EQ(opening->route, ReplayRoute::Sample);
    EXPECT_EQ(opening->offsetMs, 0);
    const auto blockOut = t.offsetOf("block_out");
    ASSERT_TRUE(blockOut);
    EXPECT_GT(*blockOut, 0);
    EXPECT_EQ(t.items().back().type, "block_in");
    EXPECT_EQ(t.items().back().route, ReplayRoute::Block);
}

TEST(FlightReplay, MissingLogIsEmpty) {
    const auto dir = tempLogDir("missing");
    EXPECT_TRUE(loadReplay(dir, "2026-11-25T18:43:04.053Z").empty());
}

TEST(ReplayClock, AdvancesBySpeed) {
    ReplayClock c;
    c.setSpeed(10);
    EXPECT_EQ(c.advance(100ms), 1000);
}

TEST(ReplayClock, PausedDoesNotAdvance) {
    ReplayClock c;
    c.setPaused(true);
    EXPECT_EQ(c.advance(1s), 0);
    c.setPaused(false);
    EXPECT_EQ(c.advance(1s), 1000);
}

TEST(ReplayClock, SpeedChangeKeepsOffset) {
    ReplayClock c;
    EXPECT_EQ(c.advance(1s), 1000);
    c.setSpeed(10);
    EXPECT_EQ(c.advance(1s), 11000);
    c.seek(500);
    EXPECT_EQ(c.offset(), 500);
}
