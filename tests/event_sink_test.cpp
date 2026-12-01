// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// EventSink: the recorder's durability rules (D-049, D-227; review 3.5, D-301).

#include "event_sink.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "event_log.h"
#include "recorder_fakes.h"

namespace blocktime {
namespace {

using namespace std::chrono_literals;
using test::Recorded;
using test::steps;
using Steps = std::vector<std::string>;

const auto kStart = std::chrono::steady_clock::time_point{} + 1h;

BlockOut blockOut() {
    BlockOut e;
    e.flightId = "2026-11-25T18:43:04.053Z";
    e.time = *parseUtc(e.flightId);
    return e;
}

std::size_t countOf(const std::vector<Recorded>& t, const std::string& what) {
    return static_cast<std::size_t>(std::count_if(t.begin(), t.end(), [&](const Recorded& r) { return r.what == what; }));
}

struct Rig {
    std::vector<Recorded> timeline;
    test::RecordingLog log{timeline};
    test::RecordingObserver observer{timeline};
    EventSink sink{log.fn(), observer, kStart};
};

TEST(EventSink, FlightEventWrittenThenTold) {
    Rig r;
    r.sink.flightEvent({"liftoff", {{"flight_id", "x"}, {"runway", "27"}, {"time", "2026-11-25T19:00:00Z"}}});
    EXPECT_EQ(steps(r.timeline), (Steps{"write liftoff", "tell liftoff"}));
    EXPECT_EQ(r.timeline.back().what, "line");  // the feed line comes last
}

TEST(EventSink, HeldEventIsStillTold) {  // today's rule: the app hears it, held or not
    Rig r;
    r.log.fail = true;
    r.sink.flightEvent({"touchdown", {{"flight_id", "x"}}});
    EXPECT_EQ(steps(r.timeline), (Steps{"tell touchdown"}));
    EXPECT_EQ(r.sink.pending(), 1u);
}

TEST(EventSink, BlockEventWrittenThenTold) {
    Rig r;
    r.sink.blockEvent(blockOut());
    EXPECT_EQ(steps(r.timeline), (Steps{"write block_out", "tell block_out"}));
}

TEST(EventSink, HeldBlockEventWarns) {
    Rig r;
    r.log.fail = true;
    r.sink.blockEvent(blockOut());
    ASSERT_FALSE(r.timeline.empty());
    EXPECT_TRUE(r.timeline.front().text.starts_with("WARNING: block_out could not be written to the log"));
    EXPECT_NE(r.timeline.front().text.find(blockOut().flightId), std::string::npos);  // its data, so it isn't lost
    EXPECT_EQ(r.timeline.back().what, "tell block_out");
}

TEST(EventSink, RetryWaitsFiveSeconds) {
    Rig r;
    r.log.fail = true;
    r.sink.history("phase_changed", {{"phase", "climb"}});
    r.log.fail = false;
    r.sink.retry(kStart + 4s);
    EXPECT_EQ(r.sink.pending(), 1u);
    r.sink.retry(kStart + 5s);
    EXPECT_EQ(r.sink.pending(), 0u);
    EXPECT_EQ(steps(r.timeline, {"write "}), (Steps{"write phase_changed"}));
}

TEST(EventSink, HeldOrderIsKept) {
    Rig r;
    r.log.fail = true;
    r.sink.history("a", {});
    r.log.fail = false;
    r.sink.history("b", {});  // waits behind the held one: written only when a's write succeeds
    EXPECT_EQ(steps(r.timeline, {"write "}), (Steps{"write a", "write b"}));
}

TEST(EventSink, HeldReportedOnceWhileHeld) {
    Rig r;
    r.log.fail = true;
    r.sink.history("a", {});
    r.sink.retry(kStart + 1s);
    r.sink.retry(kStart + 2s);
    EXPECT_EQ(countOf(r.timeline, "problem"), 1u);
    EXPECT_FALSE(r.timeline.back().text.empty());
    r.log.fail = false;
    r.sink.retry(kStart + 10s);
    EXPECT_EQ(countOf(r.timeline, "problem"), 2u);
    const auto last = std::find_if(r.timeline.rbegin(), r.timeline.rend(), [](const Recorded& x) { return x.what == "problem"; });
    EXPECT_EQ(last->text, "");  // cleared
}

TEST(EventSink, FinishPrintsLostLines) {
    Rig r;
    r.log.fail = true;
    r.sink.blockEvent(blockOut());
    r.sink.finish();
    ASSERT_EQ(r.timeline.back().what, "lost");
    EXPECT_TRUE(r.timeline.back().text.starts_with("LOST: block_out {"));
}

TEST(EventSink, RecordIsNotHeld) {
    Rig r;
    r.log.fail = true;
    EXPECT_FALSE(r.sink.record("telemetry", {{"lat", 1}}));
    EXPECT_EQ(r.sink.pending(), 0u);
    r.log.fail = false;
    EXPECT_TRUE(r.sink.record("telemetry", {{"lat", 1}}));
    EXPECT_EQ(steps(r.timeline), (Steps{"write telemetry"}));
}

}  // namespace
}  // namespace blocktime
