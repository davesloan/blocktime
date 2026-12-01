// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SeatbeltAnnouncer and its si_seatbelt lines: when BlockTime sets SayIntentions' seat-belt light (D-296).

#include <chrono>
#include <string>

#include <gtest/gtest.h>

#include "sayintentions.h"
#include "seatbelt_announcer.h"

using namespace blocktime;
using namespace std::chrono_literals;

namespace {

const TimePoint t0 = std::chrono::system_clock::from_time_t(1'700'000'000);

// Block out with the selector at `selector`, the prime sent, then liftoff.
SeatbeltAnnouncer airborne(int selector) {
    SeatbeltAnnouncer a;
    a.onSelector(selector, true, t0);
    a.onBlockOut();
    EXPECT_TRUE(a.due(t0).has_value());  // the prime
    a.onAirborne(true);
    return a;
}

}  // namespace

// ---- The URL ----

TEST(SeatbeltUrl, SetVarCarriesTheVariableValueAndCategory) {
    EXPECT_EQ(setVarUrl("k y", "SIAI_SEATBELT_LIGHT", "1", "L"),
              "https://apipri.sayintentions.ai/sapi/setVar?api_key=k%20y&var=SIAI_SEATBELT_LIGHT&value=1&category=L");
}

TEST(SeatbeltUrl, TheLoggedUrlHasNoKey) {
    const std::string url = setVarUrlForLog("SIAI_SEATBELT_LIGHT", "0", "L");
    EXPECT_EQ(url,
              "https://apipri.sayintentions.ai/sapi/setVar?api_key=<redacted>&var=SIAI_SEATBELT_LIGHT&value=0&category=L");
}

TEST(SeatbeltUrl, RedactKeysMasksEveryKeyAndSkipsEmptyOnes) {
    EXPECT_EQ(redactKeys("a=SECRET&b=DEV&c=SECRET", {"SECRET", "DEV", ""}), "a=<redacted>&b=<redacted>&c=<redacted>");
    EXPECT_EQ(redactKeys("nothing here", {""}), "nothing here");
}

// ---- The prime at block out ----

TEST(SeatbeltAnnouncer, PrimesAtBlockOutWithTheSignOnWhenOnOrAuto) {
    for (int selector : {1, 2}) {
        SeatbeltAnnouncer a;
        a.onSelector(selector, true, t0);
        a.onBlockOut();
        const auto d = a.due(t0);
        ASSERT_TRUE(d.has_value());
        EXPECT_TRUE(d->send);
        EXPECT_EQ(d->value, 1);
        EXPECT_EQ(d->trigger, "block_out");
        EXPECT_FALSE(a.due(t0 + 10s).has_value());  // once
    }
}

TEST(SeatbeltAnnouncer, PrimesWithTheSignOffWhenOff) {
    SeatbeltAnnouncer a;
    a.onSelector(0, true, t0);
    a.onBlockOut();
    const auto d = a.due(t0);
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->value, 0);
}

TEST(SeatbeltAnnouncer, ThePrimeWaitsForTheFirstSelectorReading) {
    SeatbeltAnnouncer a;
    a.onBlockOut();
    EXPECT_FALSE(a.due(t0).has_value());
    a.onSelector(2, true, t0 + 1s);
    const auto d = a.due(t0 + 1s);
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->trigger, "block_out");
    EXPECT_EQ(d->value, 1);
}

TEST(SeatbeltAnnouncer, NothingBeforeBlockOut) {
    SeatbeltAnnouncer a;
    a.onSelector(2, true, t0);
    a.onSelector(0, true, t0 + 1s);
    EXPECT_FALSE(a.due(t0 + 10s).has_value());
}

// ---- Switch moves in the air ----

TEST(SeatbeltAnnouncer, OffInTheAirSendsZeroOnceSettled) {
    SeatbeltAnnouncer a = airborne(2);
    a.onSelector(1, false, t0 + 600s);  // passing AUTO
    a.onSelector(0, false, t0 + 601s);
    EXPECT_FALSE(a.due(t0 + 602s).has_value());  // not settled yet
    const auto d = a.due(t0 + 604s);
    ASSERT_TRUE(d.has_value());
    EXPECT_TRUE(d->send);
    EXPECT_EQ(d->value, 0);
    EXPECT_EQ(d->trigger, "switch");
    EXPECT_EQ(d->state["selector"], "off");
    EXPECT_EQ(d->state["airborne"], true);
    EXPECT_EQ(d->state["last_sent"], 1);
    EXPECT_FALSE(a.due(t0 + 700s).has_value());  // once
}

TEST(SeatbeltAnnouncer, OnInTheAirSendsOne) {
    SeatbeltAnnouncer a = airborne(2);
    a.onSelector(0, false, t0 + 600s);
    ASSERT_TRUE(a.due(t0 + 610s).has_value());
    a.onSelector(1, false, t0 + 3000s);
    a.onSelector(2, false, t0 + 3001s);
    const auto d = a.due(t0 + 3005s);
    ASSERT_TRUE(d.has_value());
    EXPECT_TRUE(d->send);
    EXPECT_EQ(d->value, 1);
}

TEST(SeatbeltAnnouncer, PassingThroughAutoAndBackSendsNothing) {
    SeatbeltAnnouncer a = airborne(2);
    a.onSelector(1, false, t0 + 600s);
    a.onSelector(2, false, t0 + 601s);
    EXPECT_FALSE(a.due(t0 + 700s).has_value());
}

TEST(SeatbeltAnnouncer, AutoSettledIsLoggedAsSkippedAndForgetsTheLastValue) {
    SeatbeltAnnouncer a = airborne(2);
    a.onSelector(1, false, t0 + 600s);
    const auto skip = a.due(t0 + 605s);
    ASSERT_TRUE(skip.has_value());
    EXPECT_FALSE(skip->send);
    EXPECT_EQ(skip->reason, "auto");
    EXPECT_TRUE(skip->state["last_sent"].is_null());
    // Back to ON: the light may have gone off in AUTO, so ON is sent although 1 was the last value sent.
    a.onSelector(2, false, t0 + 3000s);
    const auto d = a.due(t0 + 3005s);
    ASSERT_TRUE(d.has_value());
    EXPECT_TRUE(d->send);
    EXPECT_EQ(d->value, 1);
}

TEST(SeatbeltAnnouncer, AMoveOnTheGroundIsSkipped) {
    SeatbeltAnnouncer a;
    a.onSelector(2, true, t0);
    a.onBlockOut();
    ASSERT_TRUE(a.due(t0).has_value());
    a.onSelector(0, true, t0 + 60s);  // still taxiing
    const auto d = a.due(t0 + 65s);
    ASSERT_TRUE(d.has_value());
    EXPECT_FALSE(d->send);
    EXPECT_EQ(d->reason, "on_ground");
}

TEST(SeatbeltAnnouncer, AfterTouchdownMovesAreSkipped) {
    SeatbeltAnnouncer a = airborne(2);
    a.onAirborne(false);
    a.onSelector(0, true, t0 + 4000s);
    const auto d = a.due(t0 + 4005s);
    ASSERT_TRUE(d.has_value());
    EXPECT_FALSE(d->send);
    EXPECT_EQ(d->reason, "on_ground");
}

TEST(SeatbeltAnnouncer, TheFlightEndingStopsEverything) {
    SeatbeltAnnouncer a = airborne(2);
    a.onFlightEnd();
    a.onSelector(0, false, t0 + 600s);
    EXPECT_FALSE(a.due(t0 + 700s).has_value());
}

TEST(SeatbeltAnnouncer, ANewFlightPrimesAgain) {
    SeatbeltAnnouncer a = airborne(2);
    a.onFlightEnd();
    a.onSelector(2, true, t0 + 9000s);
    a.onBlockOut();
    const auto d = a.due(t0 + 9000s);
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->trigger, "block_out");
}

TEST(SeatbeltAnnouncer, TheStateNamesThePhaseAndGear) {
    SeatbeltAnnouncer a = airborne(2);
    a.onPhase("cruise");
    a.onSelector(0, false, t0 + 600s);
    const auto d = a.due(t0 + 605s);
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->state["phase"], "cruise");
    EXPECT_EQ(d->state["gear_down"], false);
    EXPECT_EQ(d->state["selector_raw"], 0);
    EXPECT_EQ(d->state["settled_s"], 5);
}

// ---- The log lines ----

TEST(SeatbeltLines, TheRequestLineHasTheRedactedUrlAndTheParameters) {
    SeatbeltDecision d;
    d.send = true;
    d.value = 0;
    d.trigger = "switch";
    d.state = {{"selector", "off"}};
    const nlohmann::json e = seatbeltRequestLine(d);
    EXPECT_EQ(e["step"], "request");
    EXPECT_EQ(e["trigger"], "switch");
    EXPECT_EQ(e["value"], 0);
    EXPECT_EQ(e["url"], setVarUrlForLog("SIAI_SEATBELT_LIGHT", "0", "L"));
    EXPECT_EQ(e["params"]["var"], "SIAI_SEATBELT_LIGHT");
    EXPECT_EQ(e["params"]["value"], "0");
    EXPECT_EQ(e["params"]["category"], "L");
    EXPECT_EQ(e["state"]["selector"], "off");
}

TEST(SeatbeltLines, TheResponseLineKeepsTheBodyAndStatus) {
    SeatbeltDecision d;
    d.send = true;
    d.value = 1;
    d.trigger = "switch";
    SiCallResult r{200, R"({"status":"OK"})", "", 312};
    const nlohmann::json e = seatbeltResponseLine(d, r);
    EXPECT_EQ(e["step"], "response");
    EXPECT_EQ(e["value"], 1);
    EXPECT_EQ(e["http_status"], 200);
    EXPECT_EQ(e["body"], R"({"status":"OK"})");
    EXPECT_EQ(e["elapsed_ms"], 312);
    EXPECT_EQ(e["result"], "ok");
    EXPECT_FALSE(e.contains("error"));
}

TEST(SeatbeltLines, SayIntentionsOwnErrorIsAnError) {
    SeatbeltDecision d;
    d.send = true;
    SiCallResult r{200, R"({"error":"No active flight could be found."})", "", 90};
    const nlohmann::json e = seatbeltResponseLine(d, r);
    EXPECT_EQ(e["result"], "error");
    EXPECT_EQ(e["error"], "No active flight could be found.");
}

TEST(SeatbeltLines, AnHttpOrNetworkFailureIsAnError) {
    SeatbeltDecision d;
    d.send = true;
    EXPECT_EQ(seatbeltResponseLine(d, SiCallResult{404, "not found", "", 50})["result"], "error");
    const nlohmann::json e = seatbeltResponseLine(d, SiCallResult{0, "", "network: timed out", 8000});
    EXPECT_EQ(e["result"], "error");
    EXPECT_EQ(e["error"], "network: timed out");
}

TEST(SeatbeltLines, ALongBodyIsCut) {
    SeatbeltDecision d;
    d.send = true;
    const nlohmann::json e = seatbeltResponseLine(d, SiCallResult{200, std::string(5000, 'x'), "", 1});
    EXPECT_EQ(e["body"].get<std::string>().size(), kSeatbeltBodyLimit);
    EXPECT_EQ(e["body_truncated"], true);
}

TEST(SeatbeltLines, TheSkipLineSaysWhy) {
    SeatbeltDecision d;
    d.reason = "auto";
    d.trigger = "switch";
    d.state = {{"selector", "auto"}};
    const nlohmann::json e = seatbeltSkipLine(d);
    EXPECT_EQ(e["step"], "skipped");
    EXPECT_EQ(e["reason"], "auto");
    EXPECT_EQ(e["state"]["selector"], "auto");
}
