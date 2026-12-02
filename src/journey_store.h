// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Journeys in the database (docs/journeys.md, D-307, D-309): creating one, reading it with its derived state and next
// leg, starting it with a ship (at any leg that starts a chain), pausing, resuming and deleting it. A journey only
// points at its flights; it never changes them.

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "journey_rules.h"
#include "loads.h"
#include "planned_flight.h"
#include "sqlite_db.h"

namespace blocktime {

enum class JourneyState { Planned, Flying, Paused, Complete };

struct NewJourney {
    std::string name, layoutName, startIcao;
    int firstFlightNumber = 0;
    SkippedDigits skip;
    struct Leg {
        std::string destinationIcao;
        bool connecting = false;
    };
    std::vector<Leg> legs;
    std::string createdAt;  // UTC instant
};

struct JourneyLegView {
    std::int64_t id = 0;
    int seq = 0;
    std::string originIcao, destinationIcao, originName, destinationName;
    std::string originCity, destinationCity;  // the airport's city, or its name with no city (D-181)
    double originLat = 0, originLon = 0, destLat = 0, destLon = 0;
    double distanceNm = 0, courseDeg = 0;
    bool connecting = false;
    std::string flightNumber;
    std::optional<std::int64_t> flightId;  // its settled flight, once flown
    std::string logFlightId;               // its settled flight's log id, once flown ("" otherwise)
    bool planned = false;                  // a planned flight is this leg
};

struct JourneyView {
    std::int64_t id = 0;
    std::string name, layoutName, typeCode, family, startIcao, startName;
    std::string startCity;  // the start's city, or its name with no city (D-181)
    std::optional<std::int64_t> airplaneId;  // the ship on it now
    int firstFlightNumber = 0;
    SkippedDigits skip;
    std::vector<JourneyLegView> legs;  // by seq
    JourneyState state = JourneyState::Planned;
    // Index into legs: the leg to fly next. None while planned (no ship picked yet) and once complete.
    std::optional<std::size_t> nextLeg;

    double totalNm() const;
    int legsFlown() const;
};

// Validates the loop (checkJourney) and numbers its legs (assignFlightNumbers), then writes it in one transaction.
// Refuses a name in use and a leg number another journey's leg, a ship's free-flight number or a planned flight has.
std::optional<std::int64_t> createJourney(db::Database& db, const NewJourney& journey, std::string* error);
// Edit legs (D-312): rewrites the journey from the draft in one transaction. Locked legs (flown, or the planned one)
// keep their rows, numbers and links and are only re-sequenced; the others are deleted and written again with the
// numbers checkDraft gives. Refused, with nothing written, when checkDraft refuses; when the draft drops, reorders or
// changes a locked leg; when it changes what's fixed once a leg is locked (layout, start, starting number, skipped
// digits); or, with a ship on it and nothing locked, when it changes the layout or leaves the ship no leg to start.
// `airlineIcao` goes in front of a planned leg's number in refusals.
struct JourneyDraft;
bool updateJourney(db::Database& db, std::int64_t journeyId, const JourneyDraft& draft, std::string* error,
                   std::string_view airlineIcao = "");
std::vector<JourneyView> listJourneys(db::Database& db);  // flying, paused, planned, complete; then by name
std::optional<JourneyView> loadJourney(db::Database& db, std::int64_t journeyId);
std::optional<JourneyView> journeyOfAirplane(db::Database& db, std::int64_t airplaneId);

// Ships of the journey's layout, in the fleet, delivered, on no journey and with no planned flight, parked where a
// planned journey can start (a leg that isn't connecting) or a paused one resume (its next leg's origin). By id.
std::vector<std::int64_t> shipsThatCanFly(db::Database& db, const JourneyView& journey);

// `airlineIcao` ("XLY") goes in front of a planned leg's number in the refusals; "" leaves it out.
bool startJourney(db::Database& db, std::int64_t journeyId, std::int64_t airplaneId, std::string* error);
bool pauseJourney(db::Database& db, std::int64_t journeyId, std::string* error, std::string_view airlineIcao = "");
bool resumeJourney(db::Database& db, std::int64_t journeyId, std::int64_t airplaneId, std::string* error);
// The journey, its legs and their links to flights go; the flights and the ship stay where they are.
bool deleteJourney(db::Database& db, std::int64_t journeyId, std::string* error, std::string_view airlineIcao = "");

// The ship's journey's next leg as New Flight fills it in (Continue Journey, D-307): the kind by role (airliner
// passengers, executive VIP, freighter cargo), full load (every seat; belly cargo to the hold space and payload left)
// or, on a connecting leg, the previous leg's flight's passengers and cargo, whichever ship flew it. Refused when the
// ship isn't on a journey, isn't at the next leg's origin, or a connecting leg's previous leg isn't flown.
struct JourneyLegPlan {
    std::int64_t journeyLegId = 0;
    std::string journeyName, destinationIcao, flightNumber;
    FlightKind kind = FlightKind::Passenger;
    LoadRoll loads;
    bool connecting = false;
    std::string carriedFromIcao;  // a connecting leg: where its chain's load was boarded
    int legNumber = 0, legCount = 0;
};
// `chosenLeg` (D-317): a leg the ship was clicked on, honoured when canStartAtLeg; otherwise the derived next leg.
std::optional<JourneyLegPlan> nextLegPlan(db::Database& db, const FlightAirplane& airplane, std::string* error,
                                          std::optional<std::size_t> chosenLeg = std::nullopt);
// True when leg i can be a started journey's first leg: nothing flown, no leg planned, the leg starts a chain (isn't
// connecting) and its origin is `shipIcao` (D-317).
bool canStartAtLeg(const JourneyView& j, std::size_t i, std::string_view shipIcao);

// A journey leg's kind by the type's role: airliner passengers, executive VIP, freighter cargo (D-307).
FlightKind journeyKind(std::string_view role);
// A leg's load as Continue Journey fills it in (nextLegPlan calls it): full load by role, or on a connecting leg the
// chain's load as flown (the previous leg's flight's). nullopt (with `error`) when that leg isn't flown and
// `fullIfUnflown` is false; with it true, the page's preview looks further back up the chain, then takes a full load.
// `carriedFromLeg` gets a connecting leg's chain start's index.
std::optional<LoadRoll> journeyLegLoads(db::Database& db, const FlightAirplane& airplane, const JourneyView& journey,
                                        std::size_t legIndex, bool fullIfUnflown, std::size_t* carriedFromLeg,
                                        std::string* error);

// "" when no journey leg has the number; else why a free flight can't use it:
// "1205 is a journey leg's flight number (Around the World)."
std::string journeyNumberClash(db::Database& db, std::string_view flightNumber);

// Settling a planned flight (in settleFlight's transaction, before the planned flight is deleted). A journey leg's
// flight is linked to its leg, and the ship is released when that was the last leg; a diverted one links nothing and
// pauses the journey (D-307). `note` gets the settle notice's line, "" when the flight wasn't a journey leg. False
// (with `error`) if a write failed: the caller rolls back.
bool linkSettledLeg(db::Database& db, std::int64_t plannedFlightId, std::int64_t flightId, std::string_view arrivalIcao,
                    bool diverted, std::string* note, std::string* error);

}  // namespace blocktime
