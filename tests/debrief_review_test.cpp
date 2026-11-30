// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Claude's review (D-156, D-161): the request built from a flight, and its answer read back.

#include <algorithm>
#include <string>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "debrief_measure.h"
#include "debrief_review.h"
#include "event_log.h"
#include "flight_events.h"

using namespace blocktime;

namespace {

const std::vector<LogLine>& fixture() {
    static const std::vector<LogLine> lines =
        loadFlightEvents(BLOCKTIME_SOURCE_DIR "/tests/data/flight-klas-ksan", "2026-11-24T23:53:16.837Z");
    return lines;
}

ReviewInput input() {
    ReviewInput in;
    in.header = "KLAS → KSAN · SOX8 · N814SX (PMDG 737-800BBJ2) · out 23:53Z in 00:52Z";
    in.events = fixture();
    // A cabin crew message, which the review must not see (INTERCOM channels).
    in.events.push_back({*parseUtc("2026-11-25T00:30:00.000Z"), "atc_exchange",
                         nlohmann::json::parse(R"({"entry":{"id":1,"channel":"INTERCOM2","station_name":"Cabin Crew",
                             "incoming_message":"","outgoing_message":"Dear Guests, snacks are served.",
                             "stamp_zulu":"2026-11-25T00:30:00Z"}})")});
    in.measurements = measureFlight(in.events, false);
    in.recentMisses = {{"Beacon on before pushback"}, {}};
    return in;
}

}  // namespace

TEST(DebriefReview, TimelineOfTheFixture) {
    const std::string t = buildTimeline(fixture());
    EXPECT_NE(t.find("touchdown"), std::string::npos);
    EXPECT_NE(t.find("00:49:11 autopilot off"), std::string::npos) << t.substr(0, 2000);
    EXPECT_NE(t.find("seat belt sign on"), std::string::npos);
    EXPECT_NE(t.find("beacon on"), std::string::npos);
    EXPECT_NE(t.find("at the 1,000 ft marker"), std::string::npos);
    EXPECT_EQ(t.find("telemetry"), std::string::npos);
    EXPECT_LT(t.size(), 20000u);  // the telemetry is condensed, not copied
}

TEST(DebriefReview, RequestBody) {
    const auto body = nlohmann::json::parse(buildReviewRequest(input()));
    EXPECT_EQ(body["model"], "claude-opus-5-5");
    EXPECT_EQ(body["max_tokens"], 16000);
    EXPECT_EQ(body["thinking"]["type"], "adaptive");
    EXPECT_EQ(body["output_config"]["effort"], "medium");
    EXPECT_EQ(body["output_config"]["format"]["type"], "json_schema");
    const auto& schema = body["output_config"]["format"]["schema"];
    EXPECT_EQ(schema["additionalProperties"], false);
    EXPECT_EQ(schema["required"], nlohmann::json::array({"summary", "work_on", "landing", "atc"}));
    EXPECT_EQ(body["fallbacks"], "default");
    EXPECT_FALSE(body.contains("temperature"));
    EXPECT_TRUE(body["system"].is_string());
    const std::string user = body["messages"][0]["content"].get<std::string>();
    EXPECT_EQ(body["messages"][0]["role"], "user");
    EXPECT_NE(user.find("KLAS → KSAN"), std::string::npos);
    EXPECT_NE(user.find("Beacon on before pushback: missed"), std::string::npos);
    EXPECT_NE(user.find("SoCal Approach: Turn left heading 115, maintain 5300"), std::string::npos);
    EXPECT_NE(user.find("Pilot: Left heading 115"), std::string::npos);
    EXPECT_EQ(user.find("Cabin Crew"), std::string::npos);
    EXPECT_EQ(user.find("snacks"), std::string::npos);
    EXPECT_NE(user.find("INFO QUEBEC"), std::string::npos);
    EXPECT_NE(user.find("1 flight ago"), std::string::npos);
}

TEST(DebriefReview, ParsesAnAnswer) {
    const std::string body = R"({"id":"msg_1","model":"claude-opus-5-5","stop_reason":"end_turn",
        "content":[{"type":"thinking","thinking":""},
                   {"type":"text","text":"{\"summary\":\"A tidy flight.\",\"work_on\":[\"Beacon first\",\"Lights at 10,000\"],\"landing\":\"Firm.\",\"atc\":\"Levelled as cleared.\"}"}]})";
    const ReviewAnswer a = parseReviewResponse(200, body);
    ASSERT_TRUE(a.review) << a.error;
    EXPECT_EQ(a.review->summary, "A tidy flight.");
    EXPECT_EQ(a.review->workOn, (std::vector<std::string>{"Beacon first", "Lights at 10,000"}));
    EXPECT_EQ(a.review->landing, "Firm.");
    EXPECT_EQ(a.review->atc, "Levelled as cleared.");
    EXPECT_EQ(a.review->model, "claude-opus-5-5");
}

TEST(DebriefReview, ParsesEachFailure) {
    EXPECT_EQ(parseReviewResponse(401, R"({"type":"error","error":{"type":"authentication_error","message":"invalid x-api-key"}})").error,
              "Claude: invalid x-api-key");
    EXPECT_EQ(parseReviewResponse(529, R"({"type":"error","error":{"type":"overloaded_error","message":"Overloaded"}})").error,
              "Claude: Overloaded");
    EXPECT_EQ(parseReviewResponse(502, "<html>bad gateway</html>").error, "Claude answered HTTP 502");
    EXPECT_EQ(parseReviewResponse(200, R"({"model":"claude-opus-5-5","stop_reason":"refusal","content":[]})").error,
              "Claude declined to write it");
    EXPECT_EQ(parseReviewResponse(200, R"({"model":"claude-opus-5-5","stop_reason":"max_tokens",
        "content":[{"type":"text","text":"{\"summ"}]})").error, "Claude's answer was cut off");
    EXPECT_EQ(parseReviewResponse(200, R"({"model":"claude-opus-5-5","stop_reason":"end_turn",
        "content":[{"type":"text","text":"Sure! Here is your debrief."}]})").error, "Claude's answer wasn't readable");
    EXPECT_EQ(parseReviewResponse(200, R"({"model":"claude-opus-5-5","stop_reason":"end_turn",
        "content":[{"type":"text","text":"{\"summary\":\"x\"}"}]})").error, "Claude's answer wasn't readable");
    EXPECT_EQ(parseReviewResponse(200, "not json").error, "Claude's answer wasn't readable");
    EXPECT_FALSE(parseReviewResponse(401, "{}").review);
}

TEST(DebriefReview, TimelineStartsWithThisFlight) {
    // The lead-in before block out reaches back to the previous leg's landing: only its state at the start shows.
    const std::string t = buildTimeline(fixture());
    EXPECT_EQ(t.rfind("23:53:16 at the start: engines off, beacon off, strobes off, seat belt sign off, landing lights "
                      "off, gear down",
                      0),
              0u)
        << t.substr(0, 300);
    EXPECT_EQ(t.find("23:2"), std::string::npos);
    EXPECT_EQ(t.find("23:4"), std::string::npos);
    EXPECT_NE(t.find("no bounce after touchdown"), std::string::npos);
}

TEST(DebriefReview, NullFieldsFromSayIntentionsDontThrow) {
    // SayIntentions sends null for fields it has no value for (seen for outgoing_message and the *_english ones).
    ReviewInput in = input();
    in.events.push_back({*parseUtc("2026-11-25T00:31:00.000Z"), "atc_exchange",
                         nlohmann::json::parse(R"({"entry":{"id":2,"channel":null,"station_name":null,
                             "incoming_message":null,"outgoing_message":"Say again?","stamp_zulu":null}})")});
    in.events.push_back({*parseUtc("2026-11-25T00:31:05.000Z"), "atc_exchange",
                         nlohmann::json::parse(R"({"entry":{"id":3,"channel":"COM1","station_name":null,
                             "incoming_message":null,"outgoing_message":"Descend FL240.","stamp_zulu":null}})")});
    in.events.push_back({*parseUtc("2026-11-25T00:31:10.000Z"), "atis",
                         nlohmann::json::parse(R"({"icao":null,"letter":null,"role":"destination","text":null})")});
    std::string body;
    EXPECT_NO_THROW(body = buildReviewRequest(in));
    const std::string user = nlohmann::json::parse(body)["messages"][0]["content"].get<std::string>();
    EXPECT_EQ(user.find("Say again?"), std::string::npos);    // no channel: not known to be ATC
    EXPECT_NE(user.find("ATC: Descend FL240."), std::string::npos);
    ReviewAnswer a;
    EXPECT_NO_THROW(a = parseReviewResponse(200, R"({"model":null,"stop_reason":null,"content":[{"type":null},
        {"type":"text","text":"{\"summary\":\"x\",\"work_on\":[],\"landing\":\"\",\"atc\":\"\"}"}]})"));
    ASSERT_TRUE(a.review);
    EXPECT_EQ(a.review->model, "claude-opus-5-5");
}

// Review 1.11: an exchange logged again once ATC's reply came in is shown once, with the reply.
TEST(DebriefReview, ReloggedExchangeKeepsTheLastCopy) {
    ReviewInput in = input();
    in.events.push_back({*parseUtc("2026-11-25T00:31:00.000Z"), "atc_exchange",
                         nlohmann::json::parse(R"({"entry":{"id":7,"channel":"COM1","station_name":"SoCal Approach",
                             "incoming_message":"Request lower.","outgoing_message":"","stamp_zulu":"2026-11-25T00:31:00Z"}})")});
    in.events.push_back({*parseUtc("2026-11-25T00:31:06.000Z"), "atc_exchange",
                         nlohmann::json::parse(R"({"entry":{"id":7,"channel":"COM1","station_name":"SoCal Approach",
                             "incoming_message":"Request lower.","outgoing_message":"Descend and maintain 8,000.",
                             "stamp_zulu":"2026-11-25T00:31:00Z"}})")});
    const std::string user =
        nlohmann::json::parse(buildReviewRequest(in))["messages"][0]["content"].get<std::string>();
    const auto pilot = user.find("Pilot: Request lower.");
    ASSERT_NE(pilot, std::string::npos);
    EXPECT_EQ(user.find("Pilot: Request lower.", pilot + 1), std::string::npos);  // once
    EXPECT_NE(user.find("SoCal Approach: Descend and maintain 8,000."), std::string::npos);
}

TEST(DebriefReview, TimelineGivesHeightsAndSpeedSpells) {
    // From the first real review: without these, Claude guessed the autopilot's height and put the 260 kt spell in
    // the climb.
    const std::string t = buildTimeline(fixture());
    const auto ap = t.find("00:49:11 autopilot off at ");
    ASSERT_NE(ap, std::string::npos) << t;
    EXPECT_NE(t.substr(ap, 60).find("ft above the ground"), std::string::npos) << t.substr(ap, 60);
    EXPECT_NE(t.find("landing lights on at "), std::string::npos);
    const auto spell = t.find("above 260 kt below 10,000 ft for 1");
    ASSERT_NE(spell, std::string::npos) << t;
    EXPECT_EQ(t.substr(spell - 9, 5), "00:39") << t.substr(spell - 9, 80);
    EXPECT_NE(t.substr(spell, 100).find("descending"), std::string::npos) << t.substr(spell, 100);
}

TEST(DebriefReview, TimelineGivesFlapsInDegrees) {
    // The sim test's review read "flaps handle 8" as short of flaps 40: the handle's eighth detent is flaps 40.
    const std::string t = buildTimeline(fixture());
    EXPECT_NE(t.find("at the 1,000 ft marker: 125 kt, sinking 791 fpm, flaps 40"), std::string::npos) << t;
    EXPECT_EQ(t.find("flaps handle"), std::string::npos);
}

TEST(DebriefReview, InstructionsCarryDavesCorrections) {
    // From Dave's notes on the sim test's review (2026-11-25): these must stay in the instructions.
    const auto system = nlohmann::json::parse(buildReviewRequest(input()))["system"].get<std::string>();
    EXPECT_NE(system.find("ATC compliance never appears in summary or work_on"), std::string::npos);
    EXPECT_NE(system.find("published altitude constraint"), std::string::npos);
    EXPECT_NE(system.find("Don't comment on radio frequencies or phraseology"), std::string::npos);
    EXPECT_NE(system.find("touching down up to about 10 kt below VREF is normal"), std::string::npos);
    EXPECT_NE(system.find("never call a passed check a fault"), std::string::npos);
    // D-268 (17b): the autopilot and an autoland are praised, and ATC's wind against the sim's is never a fault.
    EXPECT_NE(system.find("never suggest hand-flying or an earlier disconnect"), std::string::npos);
    EXPECT_NE(system.find("don't comment on the touchdown's centreline offset"), std::string::npos);
    EXPECT_NE(system.find("never call that a fault or an inconsistency"), std::string::npos);
    EXPECT_EQ(system.find("No technique preferences"), std::string::npos);
}

TEST(DebriefReview, TimelineShowsTheApu) {
    const std::string t = buildTimeline(fixture());
    EXPECT_NE(t.find("23:58:23 APU switched off"), std::string::npos) << t.substr(0, 1500);
    EXPECT_NE(t.find("00:46:41 APU switched on"), std::string::npos);
    EXPECT_NE(t.find("00:47:07 APU running"), std::string::npos);
}

// D-256 (review): the marker comes just after liftoff on a flight under 200 nm, so its words must be true there too.
TEST(DebriefReview, Within200NmReadsTrueOnAShortHop) {
    std::vector<LogLine> lines = fixture();
    const auto t = *parseUtc("2026-11-24T23:59:00.000Z");
    lines.insert(std::find_if(lines.begin(), lines.end(), [&](const LogLine& l) { return l.ts > t; }),
                 LogLine{t, "flight_marker",
                         {{"marker", "within_200nm"}, {"alt_ft", 1300}, {"time", "2026-11-24T23:59:00.000Z"},
                          {"flight_id", "2026-11-24T23:53:16.837Z"}}});
    const std::string timeline = buildTimeline(lines);
    EXPECT_NE(timeline.find("within 200 nm of the destination"), std::string::npos) << timeline.substr(0, 3000);
    EXPECT_EQ(timeline.find("200 nm from the destination"), std::string::npos);
}

// --- D-268 (17b): autoland and the wind on final ---------------------------------------------------------------------

namespace {

LogLine line(const char* iso, const char* type, const char* json) {
    return {*parseUtc(iso), type, nlohmann::json::parse(json)};
}

std::vector<LogLine> autolandLines(bool onAtTouchdown) {
    return {line("2026-11-30T00:28:00.000Z", "cockpit", onAtTouchdown ? R"({"autopilot":true})" : R"({"autopilot":false})"),
            line("2026-11-30T00:29:46.020Z", "touchdown",
                 R"({"time":"2026-11-30T00:29:46.020Z","wind_dir_deg":203,"wind_kt":0,"vs_fpm":-106.0})"),
            line("2026-11-30T00:29:53.100Z", "cockpit", R"({"autopilot":false})"),
            line("2026-11-30T00:34:04.442Z", "block_in", R"({"time":"2026-11-30T00:34:04.442Z","flight_id":"F"})")};
}

}  // namespace

// Flight C (MMUN): the autopilot flew the approach and landed; it first went off 7 s after touchdown.
TEST(DebriefReview, AutolandFromTheCockpitLines) {
    EXPECT_EQ(autolandDisconnectS(autolandLines(true)), 7);
    std::vector<LogLine> stillOn = autolandLines(true);
    stillOn.erase(stillOn.begin() + 2);
    EXPECT_EQ(autolandDisconnectS(stillOn), -1);  // no disconnect logged before block in
}

TEST(DebriefReview, NoAutolandWhenOffBefore) {
    EXPECT_FALSE(autolandDisconnectS(autolandLines(false)).has_value());
    EXPECT_FALSE(autolandDisconnectS({}).has_value());
}

TEST(DebriefReview, WindOnFinalFromTelemetry) {
    const std::vector<LogLine> lines{
        line("2026-11-30T00:17:38.473Z", "phase_changed", R"({"phase":"approach","time":"2026-11-30T00:17:38.473Z"})"),
        line("2026-11-30T00:27:00.000Z", "telemetry", R"({"alt_agl_ft":1400,"wind_dir_deg":10,"wind_kt":12})"),
        line("2026-11-30T00:27:40.000Z", "telemetry", R"({"alt_agl_ft":1010,"wind_dir_deg":360,"wind_kt":9})"),
        line("2026-11-30T00:28:00.000Z", "telemetry", R"({"alt_agl_ft":880,"wind_dir_deg":358,"wind_kt":8})"),
        line("2026-11-30T00:28:40.000Z", "telemetry", R"({"alt_agl_ft":495,"wind_dir_deg":355,"wind_kt":6})"),
        line("2026-11-30T00:29:46.020Z", "touchdown",
             R"({"time":"2026-11-30T00:29:46.020Z","wind_dir_deg":203,"wind_kt":0})")};
    EXPECT_EQ(windOnFinal(lines),
              "Wind on final (the sim's, true): 1,000 ft 360° at 9 kt; 500 ft 355° at 6 kt; touchdown calm.");
}

// Review Focus 5: a log from before 0.21.0 has no telemetry wind, so no line.
TEST(DebriefReview, NoWindLineForOldLogs) {
    EXPECT_EQ(windOnFinal(fixture()), "");
    const std::string user =
        nlohmann::json::parse(buildReviewRequest(input()))["messages"][0]["content"].get<std::string>();
    EXPECT_EQ(user.find("Wind on final"), std::string::npos);
}

TEST(DebriefReview, RequestNamesTheAutoland) {
    ReviewInput in = input();
    in.events = autolandLines(true);
    in.measurements = measureFlight(in.events, false);
    const std::string user =
        nlohmann::json::parse(buildReviewRequest(in))["messages"][0]["content"].get<std::string>();
    EXPECT_NE(user.find("Autoland: the autopilot was engaged at touchdown and disconnected 7 s after."),
              std::string::npos)
        << user;
}

// D-276: the MCP in the air, each line naming only what changed since the panel before.
TEST(DebriefReview, TimelineShowsMcpChanges) {
    const std::vector<LogLine> lines{
        line("2026-11-30T00:10:00.000Z", "telemetry", R"({"on_ground":false,"alt_agl_ft":12000})"),
        line("2026-11-30T00:10:05.000Z", "autopilot_panel",
             R"({"ias_kt":250,"mach":null,"hdg":130,"alt_ft":10000,"vs_fpm":null,"lateral":"LNAV","vertical":"VNAV",)"
             R"("ap":true,"at":true})"),
        line("2026-11-30T00:20:00.000Z", "autopilot_panel",
             R"({"ias_kt":250,"mach":null,"hdg":240,"alt_ft":3000,"vs_fpm":null,"lateral":"HDG SEL","vertical":"V/S",)"
             R"("ap":true,"at":true})")};
    const std::string t = buildTimeline(lines);
    EXPECT_NE(t.find("00:10:05 MCP: SPD 250 · HDG 130 · ALT 10,000 · LNAV / VNAV · AP on · A/T on"), std::string::npos)
        << t;
    EXPECT_NE(t.find("00:20:00 MCP: HDG 240 · ALT 3,000 · HDG SEL / V/S\n"), std::string::npos) << t;
}
