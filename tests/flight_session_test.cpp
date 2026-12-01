// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// FlightSession: the recorder's ordering rules, without the sim (review 3.5, D-301).

#include "flight_session.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <numbers>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "event_log.h"
#include "log_fixture.h"
#include "recorder_fakes.h"

namespace blocktime {
namespace {

using namespace std::chrono_literals;
using test::Recorded;
using test::steps;
using Steps = std::vector<std::string>;

const TimePoint kT0 = *parseUtc("2026-11-25T18:40:00Z");
constexpr double kGateLat = 32.7336, kGateLon = -117.1897;
constexpr double kMetersPerDegLat = 6371000.0 * std::numbers::pi / 180.0;
const SimContext kSim{"C:\\MSFS\\SimObjects\\Airplanes\\pmdg 737-800\\aircraft.cfg", false, 0};

TelemetrySample atGate() {
    TelemetrySample s{};
    strcpy_s(s.title, "PMDG 737-800");
    strcpy_s(s.atcId, "N781CR");
    s.latitudeDeg = kGateLat;
    s.longitudeDeg = kGateLon;
    s.altitudeFt = s.indicatedAltitudeFt = 17;
    s.altitudeAglFt = 8;
    s.onGround = 1;
    s.parkingBrake = 1;
    s.fuelTotalLb = 13000;
    s.numEngines = 2;
    s.engCombustion[0] = s.engCombustion[1] = 1;
    return s;
}

FlightTarget target(bool accepted) {
    FlightTarget t;
    t.plannedFlightId = 7;
    t.plannedAt = "2026-11-25T18:00:00Z";
    t.simFolder = "pmdg 737-800";
    t.registration = "N781CR";
    t.originIcao = "KSAN";
    t.destinationIcao = "KSJC";
    t.originLat = kGateLat;
    t.originLon = kGateLon;
    t.accepted = accepted;
    return t;
}

struct Rig {
    std::vector<Recorded> timeline;
    test::RecordingLog log{timeline};
    test::RecordingObserver observer{timeline};
    EventSink sink{log.fn(), observer};
    FlightTargetSlot slot;
    FlightSession session{sink, slot};
    TelemetrySample s = atGate();
    TimePoint now = kT0;

    explicit Rig(bool accepted = true) { slot.set(target(accepted)); }

    std::optional<BlockEvent> sample(std::chrono::seconds later = 1s) {
        now += later;
        return session.onSample(s, true, kSim, now);
    }
    void north(double m) { s.latitudeDeg += m / kMetersPerDegLat; }
    // The brake released at the gate, then 20 m of pushback: block out.
    void blockOut() {
        sample();
        s.parkingBrake = 0;
        sample();
        north(20);
        sample();
    }
    // Airborne, landed, the brake set and the engines off: block in.
    void blockIn() {
        s.onGround = 0;
        s.altitudeAglFt = 3000;
        s.altitudeFt = s.indicatedAltitudeFt = 3000;
        north(5000);
        sample(60s);
        s.onGround = 1;
        s.altitudeAglFt = 8;
        s.altitudeFt = s.indicatedAltitudeFt = 17;
        north(2000);
        sample(600s);
        s.parkingBrake = 1;
        north(1);
        sample();
        s.engCombustion[0] = s.engCombustion[1] = 0;
        sample();
    }
    // The steps from the first that matches `from` on.
    Steps after(const std::string& from) const {
        const Steps all = steps(timeline);
        const auto it = std::find(all.begin(), all.end(), from);
        return Steps(it, all.end());
    }
};

// The written steps only, in order, from the first that matches `from`.
Steps writes(const Steps& s) {
    Steps out;
    std::copy_if(s.begin(), s.end(), std::back_inserter(out), [](const std::string& x) { return x.starts_with("write "); });
    return out;
}

TEST(FlightSession, BlockOutOrder) {
    Rig r(false);  // a plan that wasn't accepted: block out accepts it, the marker first (D-250)
    r.blockOut();
    const Steps from = r.after("write flight_accepted");
    ASSERT_FALSE(from.empty()) << "no flight_accepted marker";
    EXPECT_EQ(writes(from), (Steps{"write flight_accepted", "write block_out", "write phase_changed", "write cockpit"}));
    const Steps all = steps(r.timeline);  // the sample that confirmed it is logged before any of them
    EXPECT_EQ(*(std::find(all.begin(), all.end(), "write flight_accepted") - 1), "write telemetry");
    // Each is logged before the app hears it.
    const auto pos = [&](const std::string& x) { return std::find(from.begin(), from.end(), x) - from.begin(); };
    EXPECT_LT(pos("write block_out"), pos("tell block_out"));
    EXPECT_LT(pos("tell block_out"), pos("write phase_changed"));  // the tracker after the block event
    EXPECT_LT(pos("write phase_changed"), pos("tell phase_changed"));
    EXPECT_LT(pos("tell phase_changed"), pos("write cockpit"));  // the cockpit snapshot at block out (D-159)
}

TEST(FlightSession, AcceptedTargetHasNoMarker) {
    Rig r(true);
    r.blockOut();
    EXPECT_TRUE(r.after("write flight_accepted").empty());
    EXPECT_FALSE(r.after("write block_out").empty());
}

TEST(FlightSession, BlockInOrder) {
    Rig r;
    r.blockOut();
    r.blockIn();
    const Steps from = r.after("write block_in");
    ASSERT_GE(from.size(), 4u);
    EXPECT_EQ(Steps(from.begin(), from.begin() + 4),
              (Steps{"write block_in", "tell block_in", "write phase_changed", "tell phase_changed"}));
    const auto arrived = std::find_if(r.timeline.rbegin(), r.timeline.rend(),
                                      [](const Recorded& x) { return x.what == "write phase_changed"; });
    EXPECT_EQ(arrived->data["phase"], "arrived");  // written after block_in, as today
}

TEST(FlightSession, RecorderCrashFirst) {
    const auto dir = std::filesystem::temp_directory_path() / "blocktime-session-crash";
    std::filesystem::remove_all(dir);
    test::writeFlightFile(dir, "2026-11-25T18:00:00Z", 7,
                          {R"({"ts":"2026-11-25T18:00:00.000Z","type":"flight_accepted","data":{"planned_flight_id":7}})",
                           R"({"ts":"2026-11-25T18:43:04.053Z","type":"block_out","data":{"flight_id":"2026-11-25T18:43:04.053Z"}})"});
    Rig r;
    r.session.recoverCrash(dir);
    std::filesystem::remove_all(dir);
    ASSERT_EQ(steps(r.timeline), (Steps{"write flight_interrupted", "tell flight_interrupted"}));
    const auto it = std::find_if(r.timeline.begin(), r.timeline.end(),
                                 [](const Recorded& x) { return x.what == "write flight_interrupted"; });
    EXPECT_EQ(it->data["reason"], "recorder_crash");
    EXPECT_EQ(it->data["flight_id"], "2026-11-25T18:43:04.053Z");
}

TEST(FlightSession, NoFastSamplingOnTheGround) {
    Rig r;
    EXPECT_FALSE(r.session.wantsFastSampling());
    r.blockOut();
    EXPECT_FALSE(r.session.wantsFastSampling());
    r.blockIn();
    EXPECT_FALSE(r.session.wantsFastSampling());
}

TEST(FlightSession, AppEventLoggedThenTold) {
    Rig r;
    r.session.onAppEvent({"arrival_gate", {{"gate", "Gate 4"}}}, false);
    EXPECT_EQ(steps(r.timeline), (Steps{"write arrival_gate", "tell arrival_gate"}));
}

TEST(FlightSession, AcceptedWritesSnapshotAndTelemetry) {
    Rig r;
    r.sample();  // a good sample and the cockpit's plain state to snapshot
    r.timeline.clear();
    r.session.onAppEvent({"flight_accepted", {{"planned_flight_id", 7}}}, false);
    EXPECT_EQ(writes(steps(r.timeline)), (Steps{"write flight_accepted", "write cockpit", "write telemetry"}));
}

TEST(FlightSession, AppEventsAtExitAreOnlyLogged) {
    Rig r;
    r.session.onAppEvent({"flight_finished", {{"reason", "app_closed"}}}, true);
    EXPECT_EQ(steps(r.timeline), (Steps{"write flight_finished"}));
}

TEST(FlightSession, InvalidSampleIsLoggedOnceAndOpensNothing) {
    Rig r;
    r.s.title[0] = '\0';  // the main menu's empty title
    r.sample();
    r.s.parkingBrake = 0;
    r.sample();
    EXPECT_EQ(steps(r.timeline), (Steps{"write telemetry_invalid"}));  // once, while the problem lasts
}

TEST(FlightSession, SessionEndInterruptsTheFlight) {
    Rig r;
    r.blockOut();
    r.timeline.clear();
    r.session.onSessionEnded("sim_disconnected");
    EXPECT_EQ(steps(r.timeline), (Steps{"write flight_interrupted", "tell flight_interrupted", "tell sim_stopped"}));
}

}  // namespace
}  // namespace blocktime
