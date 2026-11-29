// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One flight's lines read back from its own log file (milestone 10, D-237).

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>

#include "event_log.h"
#include "flight_events.h"
#include "log_fixture.h"

using namespace std::chrono;
using namespace blocktime;

namespace {

constexpr const char* kFlight = "2026-11-24T23:53:16.837Z";

std::filesystem::path tempLogDir(const char* name) {
    auto dir = std::filesystem::temp_directory_path() / "blocktime-flight-events" / name;
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

// A flight file of these lines, in a fresh events folder.
std::filesystem::path flightFile(const char* name, std::initializer_list<std::string> lines) {
    return test::writeFlightFile(tempLogDir(name), "2026-11-24T08:00:00Z", 1, lines);
}

}  // namespace

TEST(EventLog, ParseUtcRoundTrips) {
    const auto t = parseUtc("2026-11-24T23:53:16.837Z");
    ASSERT_TRUE(t);
    EXPECT_EQ(formatUtc(*t), "2026-11-24T23:53:16.837Z");
    const auto whole = parseUtc("2026-11-24T23:53:16Z");
    ASSERT_TRUE(whole);
    EXPECT_EQ(*t - *whole, 837ms);
    EXPECT_FALSE(parseUtc("yesterday"));
}

TEST(FlightEvents, LoadsTheFixtureFlight) {
    const auto lines = loadFlightEvents(test::kKlasKsanDir, kFlight);
    ASSERT_GT(lines.size(), 3000u);
    const auto blockOut = std::find_if(lines.begin(), lines.end(), [](const LogLine& l) { return l.type == "block_out"; });
    ASSERT_NE(blockOut, lines.end());
    // The fixture was split with the 30 min lead-in (D-259), so it reads as it did from the daily log.
    EXPECT_LE(blockOut->ts - lines.front().ts, minutes(30));
    EXPECT_GE(blockOut->ts - lines.front().ts, minutes(29));
    EXPECT_EQ(lines.back().type, "block_in");
    EXPECT_EQ(lines.back().data["flight_id"], kFlight);
}

TEST(FlightEvents, NoFileNoLines) {
    EXPECT_TRUE(loadFlightEvents(test::kKlasKsanDir, "2026-11-20T10:00:00.000Z").empty());
    EXPECT_TRUE(loadFlightEvents(tempLogDir("empty"), kFlight).empty());
}

// D-237: the flight starts at its file's start (Start Recording), not 30 min before block out.
TEST(FlightEvents, ReadsWholeFileBeforeBlockOut) {
    const auto file = flightFile(
        "whole", {R"({"ts":"2026-11-24T08:00:00.000Z","type":"flight_accepted","data":{"planned_flight_id":1}})",
                  R"({"ts":"2026-11-24T08:01:00.000Z","type":"telemetry","data":{"on_ground":true}})",
                  R"({"ts":"2026-11-24T10:10:00.000Z","type":"block_out","data":{"flight_id":"G"}})",
                  R"({"ts":"2026-11-24T11:00:00.000Z","type":"block_in","data":{"flight_id":"G"}})"});
    const auto lines = loadFlightLines(file, "G");
    ASSERT_EQ(lines.size(), 4u);
    EXPECT_EQ(lines[0].type, "flight_accepted");
}

TEST(FlightEvents, DropsOtherFlightsLines) {
    const auto file =
        flightFile("others", {R"({"ts":"2026-11-24T10:00:00.000Z","type":"block_in","data":{"flight_id":"A"}})",
                              R"({"ts":"2026-11-24T10:05:00.000Z","type":"telemetry","data":{"on_ground":true}})",
                              R"({"ts":"2026-11-24T10:10:00.000Z","type":"block_out","data":{"flight_id":"B"}})",
                              R"({"ts":"2026-11-24T10:11:00.000Z","type":"gsx_service","data":{"flight_id":"A"}})",
                              R"(not json)",
                              R"({"ts":"2026-11-24T11:00:00.000Z","type":"block_in","data":{"flight_id":"B"}})"});
    const auto lines = loadFlightLines(file, "B");
    ASSERT_EQ(lines.size(), 3u);
    EXPECT_EQ(lines[0].type, "telemetry");
    EXPECT_EQ(lines[1].type, "block_out");
    EXPECT_EQ(lines[2].type, "block_in");
}

// An interrupted attempt and its retry share the file (D-237): the replay starts after the attempt's end.
TEST(FlightEvents, ClearsAtOtherFlightsEndForReplay) {
    const auto file = flightFile(
        "retry", {R"({"ts":"2026-11-24T09:00:00.000Z","type":"block_out","data":{"flight_id":"A"}})",
                  R"({"ts":"2026-11-24T09:05:00.000Z","type":"telemetry","data":{"on_ground":true}})",
                  R"({"ts":"2026-11-24T09:10:00.000Z","type":"flight_interrupted","data":{"flight_id":"A"}})",
                  R"({"ts":"2026-11-24T09:20:00.000Z","type":"beacon","data":{"on":true}})",
                  R"({"ts":"2026-11-24T09:30:00.000Z","type":"block_out","data":{"flight_id":"B"}})",
                  R"({"ts":"2026-11-24T10:30:00.000Z","type":"block_in","data":{"flight_id":"B"}})"});
    EXPECT_EQ(loadFlightLines(file, "B").size(), 4u);  // the debrief keeps the attempt's telemetry, as before
    const auto replay = loadFlightLines(file, "B", true);
    ASSERT_EQ(replay.size(), 3u);
    EXPECT_EQ(replay[0].type, "beacon");
}

// D-236: a retry shares its interrupted attempt's Start Recording, and starts no earlier than the interruption, in the
// debrief too. A file without a marker (split from the old logs) keeps the old window (see the test above).
TEST(FlightEvents, RetryAfterTheMarkerStartsAtTheInterruption) {
    const auto file = flightFile(
        "retry-marked", {R"({"ts":"2026-11-24T08:50:00.000Z","type":"flight_accepted","data":{"planned_flight_id":1}})",
                         R"({"ts":"2026-11-24T09:00:00.000Z","type":"block_out","data":{"flight_id":"A"}})",
                         R"({"ts":"2026-11-24T09:05:00.000Z","type":"telemetry","data":{"on_ground":true}})",
                         R"({"ts":"2026-11-24T09:10:00.000Z","type":"flight_interrupted","data":{"flight_id":"A"}})",
                         R"({"ts":"2026-11-24T09:20:00.000Z","type":"beacon","data":{"on":true}})",
                         R"({"ts":"2026-11-24T09:30:00.000Z","type":"block_out","data":{"flight_id":"B"}})",
                         R"({"ts":"2026-11-24T10:30:00.000Z","type":"block_in","data":{"flight_id":"B"}})"});
    const auto lines = loadFlightLines(file, "B");
    ASSERT_EQ(lines.size(), 3u);
    EXPECT_EQ(lines[0].type, "beacon");
}

// A block_out the text search can't see// A block_out the text search can't see (not the writer's compact form) is still found by parsing every line.
TEST(FlightEvents, BlockOutInAnotherFormStillLoads) {
    const auto file =
        flightFile("spaced", {R"({"ts": "2026-11-24T10:10:00.000Z", "type": "block_out", "data": {"flight_id": "H"}})",
                              R"({"ts":"2026-11-24T11:00:00.000Z","type":"block_in","data":{"flight_id":"H"}})"});
    EXPECT_EQ(loadFlightLines(file, "H").size(), 2u);
}

TEST(FlightEvents, OpenFlightIsEmpty) {
    const auto file =
        flightFile("open", {R"({"ts":"2026-11-24T10:10:00.000Z","type":"block_out","data":{"flight_id":"D"}})",
                            R"({"ts":"2026-11-24T10:20:00.000Z","type":"flight_interrupted","data":{"flight_id":"D"}})"});
    EXPECT_TRUE(loadFlightLines(file, "D").empty());
    EXPECT_TRUE(loadFlightLines(file, "nope").empty());
}

TEST(FlightEvents, BlockInInstantOnlyWhenAsked) {
    const auto file = flightFile(
        "instant",
        {R"({"ts":"2026-11-24T10:10:00.000Z","type":"block_out","data":{"flight_id":"B"}})",
         R"({"ts":"2026-11-24T11:00:00.000Z","type":"block_in","data":{"flight_id":"B"}})",
         R"({"ts":"2026-11-24T11:00:00.000Z","type":"phase_changed","data":{"flight_id":"B","phase":"arrived"}})",
         R"({"ts":"2026-11-24T11:00:01.000Z","type":"telemetry","data":{"on_ground":true}})"});
    EXPECT_EQ(loadFlightLines(file, "B").size(), 2u);  // the debrief and settling: up to block in
    const auto replay = loadFlightLines(file, "B", true, true);
    ASSERT_EQ(replay.size(), 3u);
    EXPECT_EQ(replay[2].type, "phase_changed");
}

// The file's end marker is never one of the flight's lines, even in block in's instant (the split's has its ts).
TEST(FlightEvents, StopsAtFinished) {
    const auto file = flightFile(
        "finished",
        {R"({"ts":"2026-11-24T10:10:00.000Z","type":"block_out","data":{"flight_id":"B"}})",
         R"({"ts":"2026-11-24T11:00:00.000Z","type":"block_in","data":{"flight_id":"B"}})",
         R"({"ts":"2026-11-24T11:00:00.000Z","type":"flight_finished","data":{"flight_id":"B","reason":"split"}})"});
    const auto replay = loadFlightLines(file, "B", true, true);
    ASSERT_EQ(replay.size(), 2u);
    EXPECT_EQ(replay.back().type, "block_in");
}
