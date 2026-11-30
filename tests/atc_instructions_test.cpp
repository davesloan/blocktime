// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// ATC's words to the ATC card's slot changes (D-197). The first rows are word for word from Dave's KSAN → KSJC leg
// (tests/data/flight-ksan-ksjc); the rest are made up from docs/dashboard.md's table. A phrase BlockTime can't read
// changes nothing: a guessed clearance is an anti-goal.

#include <ostream>

#include <gtest/gtest.h>

#include "atc_instructions.h"

using namespace blocktime;

namespace blocktime {
void PrintTo(const SlotChange& c, std::ostream* os) {
    *os << "{" << static_cast<int>(c.slot) << " " << c.title << " '" << c.value << "' aside '" << c.aside << "'}";
}
}  // namespace blocktime

namespace {

const RoutePlan kPlan{"PADRZ2", "IKAYE"};

std::vector<SlotChange> read(const char* words) { return readInstructions(words, kPlan); }

SlotChange altitude(const char* v, const char* aside = "") { return {Slot::Altitude, "ALTITUDE", v, aside}; }
SlotChange route(const char* v) { return {Slot::Route, "ROUTE", v, ""}; }
SlotChange heading(const char* v, const char* aside = "") { return {Slot::Route, "HEADING", v, aside}; }
SlotChange approach(const char* v, const char* aside = "") { return {Slot::Approach, "APPROACH", v, aside}; }
// A clearance that names no transition keeps the one the expect call gave as its aside (0.15.1).
SlotChange cleared(const char* v) {
    SlotChange c{Slot::Approach, "APPROACH", v, ""};
    c.keepAside = true;
    return c;
}

}  // namespace

TEST(AtcInstructions, Clearance) {
    EXPECT_EQ(read("Cleared to Norman Y. Mineta San Jose via the PADRZ2 departure. Then as filed. Climb via the SID. "
                   "Expect FL400 one-zero minutes after departure. Departure on 119.6. Squawk 3166. Expect runway 27"),
              (std::vector<SlotChange>{route("PADRZ2 IKAYE"), altitude("CLIMB VIA SID", "EXP FL400 +10 MIN")}));
}

TEST(AtcInstructions, InitialAltitudeClearance) {
    EXPECT_EQ(read("Cleared to San Jose via the PADRZ2 departure. Climb and maintain 5,000. Expect FL350 five minutes "
                   "after departure. Squawk 1234"),
              (std::vector<SlotChange>{route("PADRZ2 IKAYE"), altitude("5,000", "EXP FL350 +5 MIN")}));
}

TEST(AtcInstructions, TaxiOut) {
    EXPECT_EQ(read("Runway 27 taxi via A, A7, B, B1."),
              (std::vector<SlotChange>{{Slot::Taxi, "TAXI", "A, A7, B, B1", "RWY 27"}}));
}

TEST(AtcInstructions, ClimbAndMaintain) {
    EXPECT_EQ(read("Climb and maintain FL220"), (std::vector<SlotChange>{altitude("FL220")}));
}

TEST(AtcInstructions, GreetingThenClimb) {
    EXPECT_EQ(read("Los Angeles Center, Good morning, climb and maintain FL300"),
              (std::vector<SlotChange>{altitude("FL300")}));
}

TEST(AtcInstructions, DescendViaIgnoresTheAltimeter) {
    EXPECT_EQ(read("Descend via SILCN6, TROXX transition into San Jose. San Jose is currently operating west. "
                   "Altimeter 30.19"),
              (std::vector<SlotChange>{altitude("DESCEND VIA SILCN6"), route("SILCN6 TROXX")}));
}

TEST(AtcInstructions, ExpectApproach) {
    EXPECT_EQ(read("NorCal Approach, Juliet is current, thanks for that. Good morning. Expect the ILS runway 30L "
                   "approach into San Jose via KLIDE transition"),
              (std::vector<SlotChange>{approach("EXP ILS 30L", "KLIDE")}));
}

TEST(AtcInstructions, ThreeInOneCall) {
    EXPECT_EQ(read("12 miles from HIVAK. Turn left heading 320. Descend and maintain 2,700 until established on the "
                   "localizer. Cleared for the ILS runway 30L approach."),
              (std::vector<SlotChange>{heading("320", "LEFT"), altitude("2,700", "UNTIL ESTABLISHED"),
                                       cleared("CLEARED ILS 30L")}));
}

TEST(AtcInstructions, TrafficCallChangesNothing) {
    EXPECT_TRUE(read("Traffic, 9 o'clock, 5 miles, Airbus, 4,000.").empty());
}

TEST(AtcInstructions, ClearedToLand) {
    EXPECT_EQ(read("San Jose Tower, Runway 30L, Winds 360 at 4. Cleared to land."),
              (std::vector<SlotChange>{approach("CLEARED TO LAND 30L")}));
}

TEST(AtcInstructions, TaxiIn) {
    EXPECT_EQ(read("San Jose Ground, Taxi to Terminal Alpha Gate 4 via Kilo, hold short of Runway 30R"),
              (std::vector<SlotChange>{{Slot::Taxi, "TAXI", "K", "TERMINAL A GATE 4"},
                                       {Slot::HoldShort, "HOLD SHORT", "30R", ""}}));
}

TEST(AtcInstructions, TaxiInPhoneticRoute) {
    EXPECT_EQ(read("Taxi to the ramp via Alpha 7, Bravo"),
              (std::vector<SlotChange>{{Slot::Taxi, "TAXI", "A7, B", "THE RAMP"}}));
}

TEST(AtcInstructions, CrossRunway) {
    EXPECT_EQ(read("cross-runway 30R"), (std::vector<SlotChange>{{Slot::HoldShort, "HOLD SHORT", "CROSS 30R", ""}}));
}

TEST(AtcInstructions, FrequencyChangesNothing) {
    EXPECT_TRUE(read("Contact Los Angeles Center on 134.575.").empty());
    EXPECT_TRUE(read("Monitor Tower on 118.3. Good day.").empty());
    EXPECT_TRUE(read("Readback correct. ground will be on 123.9.").empty());
}

TEST(AtcInstructions, OtherCallsChangeNothing) {
    for (const char* words :
         {"Push and start approved. Tail West.", "Follow the seven-three ahead.", "Runway 27, line up and wait",
          "SoCal Departure, Radar contact.", "All aircraft, information Kilo is now current. altimeter 30.19.",
          "Welcome to San jose. Contact ground point seven. We'll see ya.", "Los Angeles Center, Good morning"}) {
        EXPECT_TRUE(read(words).empty()) << words;
    }
}

TEST(AtcInstructions, TakeoffClearanceChangesNothing) {
    EXPECT_TRUE(read("Lindbergh Tower, Runway 27, Winds calm. RNAV WNFLD, cleared for takeoff.").empty());
}

TEST(AtcInstructions, FlyHeading) { EXPECT_EQ(read("Fly heading 340"), (std::vector<SlotChange>{heading("340")})); }

TEST(AtcInstructions, Speed) {
    EXPECT_EQ(read("Maintain 210 knots"), (std::vector<SlotChange>{{Slot::Speed, "SPEED", "210 KT", ""}}));
    EXPECT_EQ(read("Resume normal speed"), (std::vector<SlotChange>{{Slot::Speed, "SPEED", "", ""}}));
}

TEST(AtcInstructions, ClearedWithTransition) {
    EXPECT_EQ(read("Cleared RNAV Y runway 27 approach, LYNDI transition"),
              (std::vector<SlotChange>{approach("CLEARED RNAV-Y 27 LYNDI")}));
}

// Dave's KSJC → KSAN leg (0.15.1): "via the KLOMN transition", then "approach, via KLOMN" with no "transition".
TEST(AtcInstructions, KsanTransitions) {
    EXPECT_EQ(read("Expect the RNAV-Z runway 27 approach via the KLOMN transition"),
              (std::vector<SlotChange>{approach("EXP RNAV-Z 27", "KLOMN")}));
    EXPECT_EQ(read("Cleared for the RNAV-Z runway 27 approach, via KLOMN"),
              (std::vector<SlotChange>{approach("CLEARED RNAV-Z 27 KLOMN")}));
    EXPECT_EQ(read("Cleared for the ILS runway 30L approach via the KLIDE transition"),
              (std::vector<SlotChange>{approach("CLEARED ILS 30L KLIDE")}));
}

// A named visual approach keeps its name (0.15.1); "the visual" has none.
TEST(AtcInstructions, NamedVisualApproach) {
    EXPECT_EQ(read("SoCal Approach, Good evening Lindbergh altimeter 30.05. Expect the Sweetwater Visual runway 27 "
                   "approach into Lindbergh"),
              (std::vector<SlotChange>{approach("EXP SWEETWATER VISUAL 27")}));
    EXPECT_EQ(read("Expect the visual runway 27 approach"), (std::vector<SlotChange>{approach("EXP VISUAL 27")}));
    EXPECT_EQ(read("Cleared Sweetwater Visual runway 27 approach"),
              (std::vector<SlotChange>{cleared("CLEARED SWEETWATER VISUAL 27")}));
}

// Review fixes: an expect call's later "via" is a transition only with the word; "via the X" in a clearance; no
// articles or verbs as a visual approach's name.
TEST(AtcInstructions, ApproachReadersDontOverreach) {
    EXPECT_EQ(read("Expect the ILS runway 30L approach via radar vectors"),
              (std::vector<SlotChange>{approach("EXP ILS 30L")}));
    EXPECT_EQ(read("Expect the ILS runway 30L approach into San Jose, descend via the SILCN6 arrival"),
              (std::vector<SlotChange>{altitude("DESCEND VIA SILCN6"), route("SILCN6"), approach("EXP ILS 30L")}));
    EXPECT_EQ(read("Cleared for the RNAV-Z runway 27 approach via the KLOMN"),
              (std::vector<SlotChange>{approach("CLEARED RNAV-Z 27 KLOMN")}));
    EXPECT_EQ(read("Expect a visual runway 27 approach"), (std::vector<SlotChange>{approach("EXP VISUAL 27")}));
    EXPECT_EQ(read("Cleared for a visual runway 27 approach"),
              (std::vector<SlotChange>{cleared("CLEARED VISUAL 27")}));
}

TEST(AtcInstructions, Direct) {
    EXPECT_EQ(read("Proceed direct KLIDE"), (std::vector<SlotChange>{route("DIRECT KLIDE")}));
    EXPECT_EQ(read("Resume own navigation"), (std::vector<SlotChange>{route("OWN NAV")}));
}

TEST(AtcInstructions, FeetAndFlightLevel) {
    EXPECT_EQ(read("Descend and maintain 11,000"), (std::vector<SlotChange>{altitude("11,000")}));
    EXPECT_EQ(read("Climb and maintain flight level 240"), (std::vector<SlotChange>{altitude("FL240")}));
    EXPECT_EQ(read("Climb and maintain 5000"), (std::vector<SlotChange>{altitude("5,000")}));
}

TEST(AtcInstructions, ClimbViaSidLater) {
    EXPECT_EQ(read("Climb via the SID"), (std::vector<SlotChange>{altitude("CLIMB VIA SID")}));
}

// Review fix: KLAS's taxi calls (tests/data/flight-klas-ksan). The crossing comes first, then the route, then the
// hold short that still applies.
TEST(AtcInstructions, KlasTaxiOutWithHoldShort) {
    EXPECT_EQ(read("Runway 8L, taxi via Yellow Taxilane, Spot 1, Charlie-2, Bravo, hold short runway 1R."),
              (std::vector<SlotChange>{{Slot::Taxi, "TAXI", "YELLOW TAXILANE, SPOT 1, C-2, B", "RWY 08L"},
                                       {Slot::HoldShort, "HOLD SHORT", "01R", ""}}));
}

TEST(AtcInstructions, CrossThenContinueTaxi) {
    SlotChange route{Slot::Taxi, "TAXI", "B", ""};
    route.keepAside = true;  // still to runway 8L
    EXPECT_EQ(read("cross-runway 1R, then continue taxi via Bravo, hold short of runway 1L"),
              (std::vector<SlotChange>{{Slot::HoldShort, "HOLD SHORT", "CROSS 01R", ""}, route,
                                       {Slot::HoldShort, "HOLD SHORT", "01L", ""}}));
}

TEST(AtcInstructions, CrossThenTaxiToTheGate) {
    EXPECT_EQ(read("cross-runway 8L, then continue taxi via B, C6, Spot 8, YELLOW TAXILANE to Terminal 3 Gate E7A"),
              (std::vector<SlotChange>{{Slot::HoldShort, "HOLD SHORT", "CROSS 08L", ""},
                                       {Slot::Taxi, "TAXI", "B, C6, SPOT 8, YELLOW TAXILANE", "TERMINAL 3 GATE E7A"}}));
}

// Milestone 17b (R14): ATC's sentences from Dave's flights of 2026-11-29 that the card missed.
TEST(AtcInstructions, DescendAltitudeFeet) {
    EXPECT_EQ(read("Shortcut for you. Turn right heading 240, descend altitude 3,000 feet, vectors for the ILS-Z runway "
                   "12R approach."),
              (std::vector<SlotChange>{heading("240", "RIGHT"), altitude("3,000")}));
}

TEST(AtcInstructions, DescendAltitudeUntilEstablished) {
    EXPECT_EQ(read("descend altitude 1,300 feet until established on the localizer"),
              (std::vector<SlotChange>{altitude("1,300", "UNTIL ESTABLISHED")}));
}

TEST(AtcInstructions, ClimbFlightLevelAlone) {
    EXPECT_EQ(read("Scepter-one-two-eight-zero, Mazatlan Control, Hola, climb FL350"),
              (std::vector<SlotChange>{altitude("FL350")}));
}

TEST(AtcInstructions, AltitudeAfterADescendVia) {
    EXPECT_EQ(read("Descend via NOSA1B, to 3,000 into Cancun"),
              (std::vector<SlotChange>{altitude("DESCEND VIA NOSA1B", "TO 3,000"), route("NOSA1B")}));
}

TEST(AtcInstructions, MaintainPhrasesUnchanged) {
    EXPECT_EQ(read("climb and maintain FL240"), (std::vector<SlotChange>{altitude("FL240")}));
    EXPECT_EQ(read("descend and maintain 5,000 until established"),
              (std::vector<SlotChange>{altitude("5,000", "UNTIL ESTABLISHED")}));
}

// Review Focus 2: a readback and a cabin announcement aren't instructions.
TEST(AtcInstructions, ClimbWordsThatArentInstructions) {
    EXPECT_TRUE(read(" ... Good morning, climbing through 18,000 for FL310").empty());
    EXPECT_TRUE(read("The seatbelt sign will stay on until we're well clear of the climb, and the crew will be up and "
                     "about once it goes off.")
                    .empty());
}
