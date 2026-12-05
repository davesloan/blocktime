// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Naming, listing and finding the per-flight log files (D-237, D-259).

#include <chrono>
#include <filesystem>
#include <fstream>
#include <initializer_list>

#include <gtest/gtest.h>

#include "event_log.h"
#include "flight_logs.h"

using namespace std::chrono;
using namespace blocktime;

namespace {

std::filesystem::path tempEventsDir(const char* name) {
    auto dir = std::filesystem::temp_directory_path() / "blocktime-flight-logs" / name;
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(flightsDir(dir));
    return dir;
}

Time at(const char* iso) { return *parseUtc(iso); }

void writeFile(const std::filesystem::path& file, std::initializer_list<const char*> lines, bool lastNewline = true) {
    std::ofstream out(file, std::ios::binary);
    std::size_t i = 0;
    for (const char* l : lines) {
        out << l;
        if (++i < lines.size() || lastNewline) out << "\n";
    }
}

constexpr const char* kOutA =
    R"({"ts":"2026-11-28T14:30:00.000Z","type":"block_out","data":{"flight_id":"2026-11-28T14:30:00.000Z"}})";
constexpr const char* kOutB =
    R"({"ts":"2026-11-28T14:50:00.000Z","type":"block_out","data":{"flight_id":"2026-11-28T14:50:00.000Z"}})";

}  // namespace

TEST(FlightLogs, NameRoundTrips) {
    const Time t = at("2026-11-28T14:03:07.456Z");
    EXPECT_EQ(flightLogName(t, 12), "flight-2026-11-28T140307Z-p12.jsonl");
    EXPECT_EQ(flightLogName(t, std::nullopt), "flight-2026-11-28T140307Z.jsonl");
    EXPECT_EQ(betweenLogName("2026-11-28"), "between-2026-11-28.jsonl");

    const auto withId = parseFlightLogName("C:/x/flight-2026-11-28T140307Z-p12.jsonl");
    ASSERT_TRUE(withId);
    EXPECT_EQ(withId->started, at("2026-11-28T14:03:07Z"));
    EXPECT_EQ(withId->plannedFlightId, 12);
    const auto without = parseFlightLogName("flight-2026-11-28T140307Z.jsonl");
    ASSERT_TRUE(without);
    EXPECT_FALSE(without->plannedFlightId);
    EXPECT_FALSE(parseFlightLogName("events-2026-11-28.jsonl"));
    EXPECT_FALSE(parseFlightLogName("flight-2026-11-28T1403Z.jsonl"));
    EXPECT_FALSE(parseFlightLogName("flight-2026-11-28T140307Z-p.jsonl"));
}

TEST(FlightLogs, ListsOldestFirstAndIgnoresOthers) {
    const auto dir = tempEventsDir("lists");
    for (const char* name : {"flight-2026-11-28T140000Z-p2.jsonl", "flight-2026-11-21T090000Z.jsonl",
                             "flight-2026-11-25T120000Z-p1.jsonl", "events-2026-11-20.jsonl", "notes.txt"}) {
        writeFile(flightsDir(dir) / name, {"{}"});
    }
    const auto files = flightLogFiles(dir);
    ASSERT_EQ(files.size(), 3u);
    EXPECT_EQ(files[0].path.filename(), "flight-2026-11-21T090000Z.jsonl");
    EXPECT_EQ(files[1].path.filename(), "flight-2026-11-25T120000Z-p1.jsonl");
    EXPECT_EQ(files[2].path.filename(), "flight-2026-11-28T140000Z-p2.jsonl");
    EXPECT_TRUE(flightLogFiles(dir / "missing").empty());
}

TEST(FlightLogs, ListsBetweenFilesOldestFirst) {
    const auto dir = tempEventsDir("between");
    std::filesystem::create_directories(betweenDir(dir));
    writeFile(betweenDir(dir) / "between-2026-11-29.jsonl", {"{}"});
    writeFile(betweenDir(dir) / "between-2026-11-28.jsonl", {"{}"});
    writeFile(betweenDir(dir) / "other.jsonl", {"{}"});
    const auto files = betweenLogFiles(dir);
    ASSERT_EQ(files.size(), 2u);
    EXPECT_EQ(files[0].filename(), "between-2026-11-28.jsonl");
}

TEST(FlightLogs, FindsFlightById) {
    const auto dir = tempEventsDir("by-id");
    writeFile(flightsDir(dir) / "flight-2026-11-28T140000Z-p1.jsonl", {kOutA});
    writeFile(flightsDir(dir) / "flight-2026-11-28T160000Z-p2.jsonl", {"{}"});
    const auto f = flightLogFor(dir, "2026-11-28T14:30:00.000Z");
    ASSERT_TRUE(f);
    EXPECT_EQ(f->path.filename(), "flight-2026-11-28T140000Z-p1.jsonl");
    EXPECT_FALSE(flightLogFor(dir, "2026-11-28T13:00:00.000Z"));  // before every file
    EXPECT_FALSE(flightLogFor(dir, "not a time"));
}

// A split file's 30 min lead-in can start before a short attempt's block out: it doesn't hold that block out.
TEST(FlightLogs, SkipsOverlappingNewerFile) {
    const auto dir = tempEventsDir("overlap");
    writeFile(flightsDir(dir) / "flight-2026-11-28T140000Z-p1.jsonl", {kOutA});
    writeFile(flightsDir(dir) / "flight-2026-11-28T142000Z-p1.jsonl", {kOutB});
    const auto f = flightLogFor(dir, "2026-11-28T14:30:00.000Z");
    ASSERT_TRUE(f);
    EXPECT_EQ(f->path.filename(), "flight-2026-11-28T140000Z-p1.jsonl");
}

TEST(FlightLogs, FindsPlannedButNotAReusedId) {
    const auto dir = tempEventsDir("planned");
    writeFile(flightsDir(dir) / "flight-2026-11-20T100000Z-p5.jsonl", {"{}"});
    writeFile(flightsDir(dir) / "flight-2026-11-28T100000Z-p5.jsonl", {"{}"});
    writeFile(flightsDir(dir) / "flight-2026-11-28T110000Z-p6.jsonl", {"{}"});
    const auto f = flightLogForPlanned(dir, 5, "2026-11-27T08:00:00Z");
    ASSERT_TRUE(f);
    EXPECT_EQ(f->path.filename(), "flight-2026-11-28T100000Z-p5.jsonl");
    EXPECT_FALSE(flightLogForPlanned(dir, 5, "2026-11-28T12:00:00Z"));
    EXPECT_FALSE(flightLogForPlanned(dir, 7, "2026-11-01T00:00:00Z"));
}

TEST(FlightLogs, LastLineSkipsTorn) {
    const auto dir = tempEventsDir("torn");
    const auto file = flightsDir(dir) / "flight-2026-11-28T140000Z.jsonl";
    writeFile(file, {kOutA, R"({"ts":"2026-11-28T14:0)"}, false);
    const auto found = lastLogLine(file);
    ASSERT_TRUE(found);
    EXPECT_EQ(found->type, "block_out");
    EXPECT_EQ(found->ts, at("2026-11-28T14:30:00Z"));
    writeFile(file, {"not json"});
    EXPECT_FALSE(lastLogLine(file));
    EXPECT_FALSE(lastLogLine(dir / "missing.jsonl"));
}

// Milestone 22 review: lastLogLine reads only the file's tail, so a long log stays cheap; the answer is the same.
TEST(FlightLogs, LastLineOfALongLog) {
    const auto dir = tempEventsDir("long");
    const auto file = flightsDir(dir) / "flight-2026-11-28T140000Z.jsonl";
    {
        std::ofstream out(file, std::ios::binary);
        for (int i = 0; i < 5000; ++i) out << R"({"ts":"2026-11-28T14:00:00.000Z","type":"sample","data":{}})" << '\n';
        out << kOutA << '\n' << R"({"ts":"2026-11-28T14:0)";  // torn
    }
    const auto found = lastLogLine(file);
    ASSERT_TRUE(found);
    EXPECT_EQ(found->type, "block_out");
}

TEST(FlightLogs, LastLineLongerThanTheTail) {
    const auto dir = tempEventsDir("long-line");
    const auto file = flightsDir(dir) / "flight-2026-11-28T140000Z.jsonl";
    const std::string big = R"({"ts":"2026-11-28T14:30:00.000Z","type":"airport","data":{"pad":")" +
                            std::string(200000, 'x') + R"("}})";
    writeFile(file, {kOutA, big.c_str()});
    const auto found = lastLogLine(file);
    ASSERT_TRUE(found);
    EXPECT_EQ(found->type, "airport");
}

// Final review C1: a flight accepted at block out (D-250) gets its marker after the release has been confirmed, so its
// file starts after its flight id (the release time).
TEST(FlightLogs, FindsAFileStartedJustAfterTheRelease) {
    const auto dir = tempEventsDir("after-release");
    writeFile(flightsDir(dir) / "flight-2026-11-28T143045Z-p1.jsonl", {kOutA});  // started 45 s after the release
    const auto f = flightLogFor(dir, "2026-11-28T14:30:00.000Z");
    ASSERT_TRUE(f);
    EXPECT_EQ(f->path.filename(), "flight-2026-11-28T143045Z-p1.jsonl");
}

// Milestone 21 (D-330): the background airline waits while Dave records.
TEST(FlightLogs, RecordingOpen) {
    const auto dir = tempEventsDir("recording-open");
    EXPECT_FALSE(recordingOpen(dir));
    const char* accepted = R"({"ts":"2026-11-28T14:00:00.000Z","type":"flight_accepted","data":{}})";
    const char* finished = R"({"ts":"2026-11-28T16:00:00.000Z","type":"flight_finished","data":{}})";
    const char* blockIn =
        R"({"ts":"2026-11-28T15:50:00.000Z","type":"block_in","data":{"flight_id":"2026-11-28T14:30:00.000Z"}})";
    writeFile(flightsDir(dir) / "flight-2026-11-27T100000Z-p1.jsonl", {accepted, finished});
    EXPECT_FALSE(recordingOpen(dir));
    writeFile(flightsDir(dir) / "flight-2026-11-28T140000Z-p2.jsonl", {accepted});
    EXPECT_TRUE(recordingOpen(dir));
    writeFile(flightsDir(dir) / "flight-2026-11-28T140000Z-p2.jsonl", {accepted, finished});
    EXPECT_FALSE(recordingOpen(dir));
    writeFile(flightsDir(dir) / "flight-2026-11-28T140000Z-p2.jsonl", {accepted, kOutA, blockIn, R"({"ts":"2026-11)"},
              false);
    EXPECT_TRUE(recordingOpen(dir)) << "a torn last line after block_in";
}
