// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Pre-Flight panel's departure conditions, read from SayIntentions' ATIS and its METAR (D-153, D-188). The texts
// are the ones logged in the KSAN → KSJC fixture.

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "departure_conditions.h"

using namespace blocktime;

namespace {

constexpr const char* kKsanAtis =
    "SAN DIEGO INTL ARPT, INFO LIMA. 1751Z. ARVG AND DPTG RWY 27. WIND CALM. VIS 10. FEW AT 20000, BKN AT 25000. "
    "TEMP 19, DP 5. ALTIM 30.09. DENSITY ALT 300 FT.";
constexpr const char* kKsanMetar =
    "KSAN 251751Z 00000KT 10SM FEW200 BKN250 19/05 A3009 RMK AO2 SLP190 T01890050 10189 20111 51006 $";
constexpr const char* kKsjcAtis =
    "NORMAN Y. MINETA SAN JOSE INTL ARPT, INFO JULIET. 1853Z. ARVG AND DPTG RWYS 30L, 30R. WIND VRB AT 4. VIS 10.";

}  // namespace

TEST(Conditions, KsanLima) {
    const auto w = atisWind(kKsanAtis);
    ASSERT_TRUE(w.has_value());
    EXPECT_TRUE(w->calm);
    EXPECT_EQ(windText(*w), "Calm");
    EXPECT_EQ(metarTemperatureC(kKsanMetar), 19);
    EXPECT_FALSE(metarPrecipitation(kKsanMetar));
    EXPECT_EQ(altimeterText("30.09"), "30.09 inHg");
}

TEST(Conditions, KsjcJuliet) {
    const auto w = atisWind(kKsjcAtis);
    ASSERT_TRUE(w.has_value());
    EXPECT_TRUE(w->variable);
    EXPECT_EQ(w->speedKt, 4);
    EXPECT_EQ(windText(*w), "Variable / 4 kt");
}

TEST(Conditions, SpokenWindWithGust) {
    const auto w = atisWind("INFO KILO. WIND 330 AT 9 GUST 15. VIS 10.");
    ASSERT_TRUE(w.has_value());
    EXPECT_EQ(w->directionDeg, 330);
    EXPECT_EQ(w->speedKt, 9);
    EXPECT_EQ(w->gustKt, 15);
    EXPECT_EQ(windText(*w), "330° / 9G15 kt");
    EXPECT_EQ(windText(*atisWind("WIND 050 AT 12.")), "050° / 12 kt");
    EXPECT_FALSE(atisWind("INFO KILO. VIS 10.").has_value());
}

TEST(Conditions, MetarWindFallback) {
    const auto gust = metarWind("KSEA 251753Z 33009G15KT 10SM");
    ASSERT_TRUE(gust.has_value());
    EXPECT_EQ(gust->directionDeg, 330);
    EXPECT_EQ(gust->speedKt, 9);
    EXPECT_EQ(gust->gustKt, 15);
    const auto vrb = metarWind("KSJC 251853Z VRB04KT 10SM");
    ASSERT_TRUE(vrb.has_value());
    EXPECT_TRUE(vrb->variable);
    EXPECT_EQ(vrb->speedKt, 4);
    EXPECT_TRUE(metarWind(kKsanMetar)->calm);
    EXPECT_FALSE(metarWind("KSAN 251751Z 10SM").has_value());
}

TEST(Conditions, Temperatures) {
    EXPECT_EQ(metarTemperatureC("EGLL 251750Z 24008KT 9999 M02/M05 Q1013"), -2);
    EXPECT_FALSE(metarTemperatureC("KSAN 251751Z 00000KT").has_value());
}

TEST(Conditions, Precipitation) {
    EXPECT_TRUE(metarPrecipitation("KSEA 251753Z 18010KT 5SM -RA BR OVC012 09/08 A2992"));
    EXPECT_TRUE(metarPrecipitation("KMCO 251753Z 27015G25KT 2SM +TSRA BKN020CB 24/22 A2990"));
    EXPECT_TRUE(metarPrecipitation("KDEN 251753Z 36012KT 1SM SHSN OVC008 M03/M05 A3001"));
    EXPECT_TRUE(metarPrecipitation("KORD 251753Z 05008KT 3SM FZDZ OVC010 M01/M02 A3010"));
    EXPECT_FALSE(metarPrecipitation("KSFO 251753Z 28012KT 10SM VCSH FEW020 15/10 A3001"));
    EXPECT_FALSE(metarPrecipitation("KSFO 251753Z 28012KT 4SM BR FEW200 15/10 A3001"));
    EXPECT_FALSE(metarPrecipitation(""));
}

TEST(Conditions, HpaAltimeter) {
    EXPECT_EQ(altimeterText("1013"), "1013 hPa");
    EXPECT_EQ(altimeterText(""), "");
}

// D-193, D-201: the ATIS letter as its ICAO word, in ICAO's spelling.
TEST(PhoneticWord, Letters) {
    EXPECT_EQ(phoneticWord("J"), "JULIETT");
    EXPECT_EQ(phoneticWord("L"), "LIMA");
    EXPECT_EQ(phoneticWord("a"), "ALFA");
    EXPECT_EQ(phoneticWord("X"), "XRAY");
    EXPECT_EQ(phoneticWord("Z"), "ZULU");
    EXPECT_EQ(phoneticWord(""), "");
    EXPECT_EQ(phoneticWord("JJ"), "");
    EXPECT_EQ(phoneticWord("7"), "");
}

// The arrival ATIS readouts (D-193), from the logged KSJC ATIS.
TEST(AtisReaders, ApproachesAndRunways) {
    const char* ksjc = "NORMAN Y. MINETA SAN JOSE INTL ARPT, INFO JULIET. 1853Z. ARVG AND DPTG RWYS 30L, 30R. WIND VRB AT "
                       "4. VIS 10. TEMP 17, DP 12. ALTIM 30.19. ILS RWY 30L AND RNAV-Z RWY 30R APCHS IN USE. VISUAL APCHS "
                       "IN USE.";
    EXPECT_EQ(atisApproaches(ksjc), "ILS 30L · RNAV-Z 30R");
    EXPECT_EQ(atisApproaches("SWEETWATER VISUAL RWY 27 APCH IN USE."), "SWEETWATER VISUAL 27");  // 0.15.1
    EXPECT_EQ(atisApproaches("ILS RWY 30L AND VISUAL RWY 30R APCHS IN USE."), "ILS 30L · VISUAL 30R");
    EXPECT_EQ(atisApproaches("EXPECT VISUAL RWY 27."), "VISUAL 27");
    EXPECT_EQ(runwayList("30L,30R"), "30L 30R");
    EXPECT_EQ(runwayList("27"), "27");
    EXPECT_EQ(runwayList(""), "");
}

// The tower's wind in a landing clearance (the short-final WIND readout).
TEST(AtisWind, TowerWords) {
    const auto w = atisWind("San Jose Tower, Runway 30L, Winds 360 at 4. Cleared to land.");
    ASSERT_TRUE(w.has_value());
    EXPECT_EQ(windText(*w), "360° / 4 kt");
    const auto calm = atisWind("Lindbergh Tower, Runway 27, Winds calm. RNAV WNFLD, cleared for takeoff.");
    ASSERT_TRUE(calm.has_value());
    EXPECT_TRUE(calm->calm);
}

// Milestone 17b (D-270): the runways the spoken ATIS names, every phrase in Dave's logs.
using Rwys = std::vector<std::string>;

TEST(DepartureConditions, AtisRunwaysArvgAndDptg) {
    EXPECT_EQ(atisRunwaysInUse(kKsanAtis, RunwayUse::Departing), (Rwys{"27"}));
    EXPECT_EQ(atisRunwaysInUse(kKsanAtis, RunwayUse::Arriving), (Rwys{"27"}));
    EXPECT_EQ(atisRunwaysInUse("INFO MIKE. ARVG AND DPTG RWYS 16L, 16R, 17. WIND", RunwayUse::Departing),
              (Rwys{"16L", "16R", "17"}));
    EXPECT_EQ(atisRunwaysInUse("INFO NOVEMBER. ARVG AND DPTG RWYS 10R, 10L, 3. WIND", RunwayUse::Arriving),
              (Rwys{"10R", "10L", "03"}));
    EXPECT_EQ(atisRunwaysInUse("INFO KILO. ARVG AND DPTG RWYS 12R, 12L. WIND", RunwayUse::Departing),
              (Rwys{"12R", "12L"}));
}

TEST(DepartureConditions, AtisRunwaysSplitByUse) {
    const char* bravo = "MEMPHIS INTL ARPT, INFO BRAVO. 1907Z. ARVG RWYS 36C, 27. DPTG RWY 27. WIND 250 AT 16 GUSTING 31.";
    EXPECT_EQ(atisRunwaysInUse(bravo, RunwayUse::Departing), (Rwys{"27"}));
    EXPECT_EQ(atisRunwaysInUse(bravo, RunwayUse::Arriving), (Rwys{"36C", "27"}));
    EXPECT_EQ(atisRunwaysInUse("INFO CHARLIE. 1954Z. ARVG RWYS 36C, 36R, 27. DPTG RWYS 36L, 36R, 27. WIND",
                               RunwayUse::Departing),
              (Rwys{"36L", "36R", "27"}));
    EXPECT_EQ(atisRunwaysInUse("INFO QUEBEC. ARVG RWYS 1L, 10. DPTG RWYS 1L, 1R, 10. WIND", RunwayUse::Departing),
              (Rwys{"01L", "01R", "10"}));
    EXPECT_EQ(atisRunwaysInUse("INFO FOXTROT. ARVG RWYS 26L, 19L, 19R. DPTG RWYS 26R, 19L, 19R. WIND",
                               RunwayUse::Departing),
              (Rwys{"26R", "19L", "19R"}));
}

TEST(DepartureConditions, AtisWithoutRunwaysGivesNone) {
    EXPECT_TRUE(atisRunwaysInUse("INFO ALFA. WIND CALM. VIS 10.", RunwayUse::Departing).empty());
    EXPECT_TRUE(atisRunwaysInUse("", RunwayUse::Arriving).empty());
}
