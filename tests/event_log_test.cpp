// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include <chrono>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "block_detector.h"
#include "event_log.h"
#include "flight_events.h"
#include "flight_logs.h"
#include "flight_replay.h"
#include "flight_settlement.h"
#include "open_flight.h"

using namespace std::chrono;
using namespace blocktime;

TEST(FormatUtc, MillisecondsAndZ) {
    const auto t = sys_days{2026y / 11 / 22} + 14h + 3min + 7s + 123ms;
    EXPECT_EQ(formatUtc(t), "2026-11-22T14:03:07.123Z");
}

TEST(FormatUtc, WholeSecondHasZeroMillis) {
    const auto t = sys_days{2026y / 11 / 22} + 14h;
    EXPECT_EQ(formatUtc(t), "2026-11-22T14:00:00.000Z");
}

TEST(FormatUtc, SubMillisecondIsTruncated) {
    const auto t = sys_days{2026y / 11 / 22} + 14h + 999us;
    EXPECT_EQ(formatUtc(t), "2026-11-22T14:00:00.000Z");
}

// --- The writer and its readers together (review 1.10): every reader of a flight depends on the writer's text. ---

namespace {

class EventLogFiles : public ::testing::Test {
protected:
    void SetUp() override {
        dir_ = std::filesystem::temp_directory_path() /
               ("blocktime-test-EventLogFiles-" +
                std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()));
        std::filesystem::remove_all(dir_);
    }
    void TearDown() override { std::filesystem::remove_all(dir_); }

    // Today's between-flights file (D-237).
    std::filesystem::path todayFile() const { return betweenDir(dir_) / betweenLogName(utcTimestamp().substr(0, 10)); }

    std::vector<std::string> fileLines() const { return linesOf(todayFile()); }

    static std::vector<std::string> linesOf(const std::filesystem::path& file) {
        std::ifstream in(file, std::ios::binary);
        std::vector<std::string> out;
        for (std::string l; std::getline(in, l);) out.push_back(l);
        return out;
    }

    std::filesystem::path dir_;
};

}  // namespace

TEST_F(EventLogFiles, WrittenFlightReadsBack) {
    EventLog log(dir_);
    ASSERT_TRUE(log.write("flight_accepted", {{"planned_flight_id", 7}, {"at_block_out", false}}));
    const auto now = floor<milliseconds>(system_clock::now());
    BlockOut out;
    out.flightId = formatUtc(now);
    out.time = now;
    out.latDeg = 47.53;
    out.lonDeg = -122.302;
    out.fuelLb = 20000.4;
    out.plannedFlightId = 7;
    out.aircraftFolder = "pmdg 737-800bbj2";
    out.parking = "Gate A1";
    ASSERT_TRUE(log.write("block_out", toJson(BlockEvent{out})));
    EXPECT_EQ(findOpenFlight(dir_), out.flightId);

    ASSERT_TRUE(log.write("phase_changed",
                          {{"flight_id", out.flightId}, {"phase", "taxi_out"}, {"time", formatUtc(now + 1s)}}));
    BlockIn in;
    in.flightId = out.flightId;
    in.time = now + 2h;
    in.shutdownTime = now + 2h;
    in.latDeg = 32.7336;
    in.lonDeg = -117.19;
    in.fuelLb = 9400.6;
    in.shutdownFuelLb = 9400.6;
    in.blockTimeS = 7200;
    in.parking = "Gate 5";
    ASSERT_TRUE(log.write("block_in", toJson(BlockEvent{in})));
    EXPECT_FALSE(findOpenFlight(dir_).has_value());

    const auto f = findFlownFlight(dir_, 7, "2000-01-01T00:00:00Z", {});
    ASSERT_TRUE(f.has_value());
    EXPECT_EQ(f->logFlightId, out.flightId);
    EXPECT_EQ(f->blockOutAt, out.flightId.substr(0, 19) + "Z");
    EXPECT_EQ(f->fuelOutLb, 20000);
    EXPECT_EQ(f->fuelInLb, 9401);
    EXPECT_EQ(f->blockS, 7200);
    EXPECT_DOUBLE_EQ(f->inLat, 32.7336);
    EXPECT_EQ(f->originParking, "Gate A1");
    EXPECT_EQ(f->arrivalParking, "Gate 5");
    ASSERT_GE(f->phases.size(), 1u);
    EXPECT_EQ(f->phases.front().phase, "taxi_out");

    EXPECT_EQ(loadFlightEvents(dir_, out.flightId).size(), 4u);  // from Start Recording's marker (D-237)

    // flightLogFor finds the flight's file by its block_out's text (D-237). If the writer's form changed, the flight
    // wouldn't be found; this pins the form.
    bool blockOutSeen = false;
    for (const auto& file : flightLogFiles(dir_)) {
        std::ifstream lines(file.path, std::ios::binary);
        std::string text;
        while (std::getline(lines, text)) {
            EXPECT_TRUE(text.starts_with(R"({"ts":")")) << text;
            if (text.find(R"("type":"block_out")") != std::string::npos &&
                text.find(R"("flight_id":")" + out.flightId + '"') != std::string::npos) {
                blockOutSeen = true;
            }
        }
    }
    EXPECT_TRUE(blockOutSeen);
}

TEST_F(EventLogFiles, TornLastLineIsRepaired) {
    std::filesystem::create_directories(betweenDir(dir_));
    std::ofstream(todayFile(), std::ios::binary) << R"({"ts":"2026-11-27T10:00:00.000Z","type":"block_o)";
    EventLog log(dir_);
    ASSERT_TRUE(log.write("recorder_started", {{"version", "test"}}));
    const auto lines = fileLines();
    ASSERT_EQ(lines.size(), 2u);
    const auto j = nlohmann::json::parse(lines[1], nullptr, false);
    ASSERT_FALSE(j.is_discarded());
    EXPECT_EQ(j["type"], "recorder_started");
}

TEST_F(EventLogFiles, KeysAreInTheOrderTheReadersExpect) {
    EventLog log(dir_);
    ASSERT_TRUE(log.write("block_in", {{"flight_id", "x"}}));
    const auto lines = fileLines();
    ASSERT_EQ(lines.size(), 1u);
    // The readers' pre-filters match this text before parsing (open_flight, flight_settlement, flight_history).
    EXPECT_EQ(lines[0].substr(0, 7), R"({"ts":")");
    EXPECT_NE(lines[0].find(R"(","type":"block_in","data":{)"), std::string::npos) << lines[0];
}

TEST_F(EventLogFiles, BadUtf8IsReplacedNotThrown) {
    EventLog log(dir_);
    ASSERT_TRUE(log.write("telemetry", {{"title", std::string("PMDG \xff 737")}}));
    const auto lines = fileLines();
    ASSERT_EQ(lines.size(), 1u);
    const auto j = nlohmann::json::parse(lines[0], nullptr, false);
    ASSERT_FALSE(j.is_discarded());
    EXPECT_NE(j["data"]["title"].get<std::string>().find("\xEF\xBF\xBD"), std::string::npos);
}

// --- One file per flight (D-237, D-253) ---

namespace {

std::string typeOf(const std::string& line) { return nlohmann::json::parse(line).value("type", ""); }
nlohmann::json dataOf(const std::string& line) { return nlohmann::json::parse(line)["data"]; }
system_clock::time_point tsOf(const std::string& line) {
    return *parseUtc(nlohmann::json::parse(line)["ts"].get<std::string>());
}

nlohmann::json accepted(int planned, bool atBlockOut = false) {
    return {{"planned_flight_id", planned}, {"at_block_out", atBlockOut}};
}

void writeText(const std::filesystem::path& file, std::initializer_list<const char*> lines) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    for (const char* l : lines) out << l << "\n";
}

}  // namespace

TEST_F(EventLogFiles, BetweenFlightsGoesToDailyBetweenFile) {
    EventLog log(dir_);
    ASSERT_TRUE(log.write("recorder_started", {{"version", "test"}}));
    EXPECT_FALSE(log.inFlight());
    EXPECT_EQ(log.currentPath(), todayFile());
    EXPECT_EQ(fileLines().size(), 1u);
    EXPECT_TRUE(flightLogFiles(dir_).empty());
}

TEST_F(EventLogFiles, AcceptOpensFlightFile) {
    EventLog log(dir_);
    ASSERT_TRUE(log.write("recorder_started", {{"version", "test"}}));
    ASSERT_TRUE(log.write("flight_accepted", accepted(7)));
    ASSERT_TRUE(log.write("telemetry", {{"on_ground", true}}));
    EXPECT_TRUE(log.inFlight());
    const auto files = flightLogFiles(dir_);
    ASSERT_EQ(files.size(), 1u);
    EXPECT_EQ(files[0].plannedFlightId, 7);
    EXPECT_EQ(log.currentPath(), files[0].path);
    const auto lines = linesOf(files[0].path);
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(typeOf(lines[0]), "flight_accepted");
    EXPECT_EQ(fileLines().size(), 1u);  // recorder_started stayed between flights
}

TEST_F(EventLogFiles, FinishedClosesFile) {
    EventLog log(dir_);
    ASSERT_TRUE(log.write("flight_accepted", accepted(7)));
    ASSERT_TRUE(log.write("flight_finished", {{"planned_flight_id", 7}, {"flight_id", "x"}, {"reason", "done_for_now"}}));
    EXPECT_FALSE(log.inFlight());
    ASSERT_TRUE(log.write("telemetry", {{"on_ground", true}}));
    const auto lines = linesOf(flightLogFiles(dir_)[0].path);
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(typeOf(lines[1]), "flight_finished");
    EXPECT_EQ(fileLines().size(), 1u);
}

// Review Focus 4: Start Recording on a new flight when the last one never got Done for now.
TEST_F(EventLogFiles, AcceptWhileOpenFinishesTheOld) {
    EventLog log(dir_);
    ASSERT_TRUE(log.write("flight_accepted", accepted(7)));
    ASSERT_TRUE(log.write("block_out", {{"flight_id", "2026-11-28T10:00:00.000Z"}}));
    ASSERT_TRUE(log.write("block_in", {{"flight_id", "2026-11-28T10:00:00.000Z"}}));
    ASSERT_TRUE(log.write("gsx_service", {{"service", "deboarding"}}));
    ASSERT_TRUE(log.write("flight_accepted", accepted(8)));
    ASSERT_TRUE(log.write("telemetry", {{"on_ground", true}}));
    const auto files = flightLogFiles(dir_);
    ASSERT_EQ(files.size(), 2u);
    const auto old = linesOf(files[0].path);
    ASSERT_EQ(old.size(), 5u);
    EXPECT_EQ(typeOf(old.back()), "flight_finished");
    EXPECT_EQ(dataOf(old.back())["reason"], "next_start");
    EXPECT_EQ(dataOf(old.back())["planned_flight_id"], 7);
    EXPECT_EQ(dataOf(old.back())["flight_id"], "2026-11-28T10:00:00.000Z");
    EXPECT_EQ(files[1].plannedFlightId, 8);
    EXPECT_EQ(linesOf(files[1].path).size(), 2u);
}

// Review Focus 1: killed between Start Recording and block out, then started again.
TEST_F(EventLogFiles, ReopensUnfinishedFlightFile) {
    std::filesystem::path file;
    {
        EventLog log(dir_);
        ASSERT_TRUE(log.write("flight_accepted", accepted(7)));
        file = log.currentPath();
    }
    EventLog again(dir_);
    EXPECT_TRUE(again.inFlight());
    ASSERT_TRUE(again.write("recorder_started", {{"version", "test"}}));
    EXPECT_EQ(again.currentPath(), file);
    EXPECT_EQ(linesOf(file).size(), 2u);
}

TEST_F(EventLogFiles, FinishedFileIsNotReopened) {
    {
        EventLog log(dir_);
        ASSERT_TRUE(log.write("flight_accepted", accepted(7)));
        ASSERT_TRUE(log.write("flight_finished", {{"reason", "done_for_now"}}));
    }
    EventLog again(dir_);
    EXPECT_FALSE(again.inFlight());
}

// Review Focus 2: a crash tore the flight file's last line.
TEST_F(EventLogFiles, ReopenAfterTornLine) {
    const auto file = flightsDir(dir_) / "flight-2026-11-28T100000Z-p7.jsonl";
    writeText(file, {R"({"ts":"2026-11-28T10:00:00.000Z","type":"flight_accepted","data":{"planned_flight_id":7}})"});
    std::ofstream(file, std::ios::binary | std::ios::app) << R"({"ts":"2026-11-28T10:05:00.000Z","type":"teleme)";
    EventLog log(dir_);
    EXPECT_TRUE(log.inFlight());
    ASSERT_TRUE(log.write("recorder_started", {{"version", "test"}}));
    const auto lines = linesOf(file);
    ASSERT_EQ(lines.size(), 3u);
    EXPECT_EQ(typeOf(lines[2]), "recorder_started");
}

TEST_F(EventLogFiles, LeadInSinceLastFinished) {
    writeText(flightsDir(dir_) / "flight-2026-11-28T100000Z-p7.jsonl",
              {R"({"ts":"2026-11-28T10:00:00.000Z","type":"flight_accepted","data":{}})",
               R"({"ts":"2026-11-28T12:00:00.000Z","type":"flight_finished","data":{"reason":"done_for_now"}})"});
    writeText(betweenDir(dir_) / "between-2026-11-28.jsonl",
              {R"({"ts":"2026-11-28T11:59:00.000Z","type":"telemetry","data":{}})",
               R"({"ts":"2026-11-28T12:30:00.000Z","type":"sim_connected","data":{}})", "torn",
               R"({"ts":"2026-11-28T12:40:00.000Z","type":"telemetry","data":{}})"});
    const auto lines = leadInLines(dir_);
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(typeOf(lines[0]), "sim_connected");
}

// Review Focus 3: the last flight finished yesterday.
TEST_F(EventLogFiles, LeadInAcrossMidnight) {
    writeText(flightsDir(dir_) / "flight-2026-11-27T200000Z-p7.jsonl",
              {R"({"ts":"2026-11-27T23:00:00.000Z","type":"flight_finished","data":{}})"});
    writeText(betweenDir(dir_) / "between-2026-11-26.jsonl",
              {R"({"ts":"2026-11-26T10:00:00.000Z","type":"telemetry","data":{}})"});
    writeText(betweenDir(dir_) / "between-2026-11-27.jsonl",
              {R"({"ts":"2026-11-27T22:00:00.000Z","type":"telemetry","data":{}})",
               R"({"ts":"2026-11-27T23:30:00.000Z","type":"cockpit","data":{}})"});
    writeText(betweenDir(dir_) / "between-2026-11-28.jsonl",
              {R"({"ts":"2026-11-28T00:10:00.000Z","type":"sim_connected","data":{}})"});
    const auto lines = leadInLines(dir_);
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(typeOf(lines[0]), "cockpit");
    EXPECT_EQ(typeOf(lines[1]), "sim_connected");
}

TEST_F(EventLogFiles, LeadInWithNoFlightFiles) {
    writeText(betweenDir(dir_) / "between-2026-11-27.jsonl",
              {R"({"ts":"2026-11-27T22:00:00.000Z","type":"telemetry","data":{}})"});
    writeText(betweenDir(dir_) / "between-2026-11-28.jsonl",
              {R"({"ts":"2026-11-28T00:10:00.000Z","type":"sim_connected","data":{}})"});
    EXPECT_EQ(leadInLines(dir_).size(), 2u);
}

// D-253: a flight accepted at block out starts with the pre-flight logged since the last flight's end.
TEST_F(EventLogFiles, AtBlockOutStartsWithLeadIn) {
    EventLog log(dir_);
    ASSERT_TRUE(log.write("flight_accepted", accepted(7)));
    ASSERT_TRUE(log.write("flight_finished", {{"reason", "done_for_now"}}));
    ASSERT_TRUE(log.write("sim_connected", {{"app_name", "KittyHawk"}}));
    ASSERT_TRUE(log.write("telemetry", {{"on_ground", true}}));
    ASSERT_TRUE(log.write("flight_accepted", accepted(8, true)));
    ASSERT_TRUE(log.write("block_out", {{"flight_id", "x"}}));
    const auto files = flightLogFiles(dir_);
    ASSERT_EQ(files.size(), 2u);
    const auto lines = linesOf(files[1].path);
    ASSERT_EQ(lines.size(), 4u);
    EXPECT_EQ(typeOf(lines[0]), "sim_connected");
    EXPECT_EQ(typeOf(lines[1]), "telemetry");
    EXPECT_EQ(typeOf(lines[2]), "flight_accepted");
    EXPECT_EQ(typeOf(lines[3]), "block_out");
    // Named for the marker, not the older lead-in (the planned flight is found by a start after it was planned).
    EXPECT_EQ(files[1].started, floor<seconds>(tsOf(lines[2])));
}

TEST_F(EventLogFiles, FailedCreateKeepsRouting) {
    std::filesystem::create_directories(dir_);
    std::ofstream(flightsDir(dir_), std::ios::binary) << "a file where the folder should be";
    EventLog log(dir_);
    EXPECT_FALSE(log.write("flight_accepted", accepted(7)));
    EXPECT_FALSE(log.inFlight());
    ASSERT_TRUE(log.write("telemetry", {{"on_ground", true}}));
    EXPECT_EQ(log.currentPath(), todayFile());
}

// Final review C1: a flight accepted at block out, read back the way settling, the replay and the review read it.
TEST_F(EventLogFiles, AtBlockOutFlightReadsBack) {
    EventLog log(dir_);
    const std::string id = formatUtc(floor<milliseconds>(system_clock::now()) - 30s);  // the release, before the marker
    ASSERT_TRUE(log.write("flight_accepted", accepted(7, true)));
    ASSERT_TRUE(log.write("block_out", {{"flight_id", id}, {"planned_flight_id", 7}}));
    ASSERT_TRUE(log.write("block_in", {{"flight_id", id}}));
    EXPECT_EQ(loadFlightEvents(dir_, id).size(), 3u);
    EXPECT_TRUE(replayLogAvailable(dir_, id));
}

// Final review C2: through EventLog itself, the lead-in starts after the last flight's end, not at the oldest line.
TEST_F(EventLogFiles, AtBlockOutLeadInStartsAfterTheLastFlight) {
    writeText(flightsDir(dir_) / "flight-2026-11-27T100000Z-p7.jsonl",
              {R"({"ts":"2026-11-27T10:00:00.000Z","type":"flight_accepted","data":{}})",
               R"({"ts":"2026-11-27T12:00:00.000Z","type":"flight_finished","data":{"reason":"done_for_now"}})"});
    writeText(betweenDir(dir_) / "between-2026-11-27.jsonl",
              {R"({"ts":"2026-11-27T09:00:00.000Z","type":"telemetry","data":{}})",
               R"({"ts":"2026-11-27T13:00:00.000Z","type":"sim_connected","data":{}})"});
    EventLog log(dir_);
    ASSERT_TRUE(log.write("flight_accepted", accepted(8, true)));
    const auto lines = linesOf(log.currentPath());
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(typeOf(lines[0]), "sim_connected");
    EXPECT_EQ(typeOf(lines[1]), "flight_accepted");
}
