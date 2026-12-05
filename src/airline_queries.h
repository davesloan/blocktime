// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Read-only views of the airline database for the screens: the airplanes, the ledger and the cash (docs/database.md).

#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "catalog.h"
#include "dates.h"
#include "local_time.h"
#include "money.h"
#include "pricing.h"
#include "sqlite_db.h"

namespace blocktime {

struct AirplaneView {
    std::int64_t airplaneId = 0;  // lease order; the ship's number (D-304)
    std::string typeCode, layoutName, locationIcao;
    int fuelOnBoardLb = 0;
    Cents hourlyLeaseCents = 0;  // per block hour (D-284)
    bool awaitingDelivery = false;
    std::optional<Date> returnedOn;  // set once the lease has ended
    std::string returnReason;        // "" while leased, "returned" ("unpaid" only before milestone 18)
    int flights = 0;                 // settled flights (D-097 undone: counted from the database now)
    double blockHours = 0;           // their block time
    bool hasProfile = true;          // its layout has a SimBrief profile; without one it can't be flown (D-304)
};

struct LedgerLeg {
    std::string blockInAt, text;  // "Ship 3 KPHX–KOAK"
    Cents netCents = 0;
};

struct LedgerView {
    std::string postedAt;  // UTC instant, YYYY-MM-DDTHH:MM:SSZ; a group's is its latest leg's block in
    std::string text;      // "Ship 1 KBFI–KSAN · Lease"; a group: "West Coast Hops - Reverse · 4 Dec · 11 legs"
    Cents amountCents = 0;
    std::string date;              // "4 Dec 2026" in the display zone; empty when built by hand
    std::string groupKey;          // a group's journey and local day, so the screen keeps it open across refreshes
    std::vector<LedgerLeg> legs;   // a group's background legs, newest first; empty for Dave's own lines
};

std::vector<AirplaneView> listAirplanes(db::Database& db);  // by airplane_id
// Newest first, then the latest written first. Dave's lines one by one; background legs as one entry per rotation per
// local day of block in (`zone`), at their latest block in, with its legs (D-337).
std::vector<LedgerView> listLedger(db::Database& db, const std::chrono::time_zone* zone = displayZone());

Cents cashCents(db::Database& db);                                // the sum of every ledger line
// Lines posted at or before `instant`; nullopt if the read failed (never $0 then: a lease is returned on it, 1.4).
std::optional<Cents> cashCentsAsOf(db::Database& db, std::string_view instant);
int airportCount(db::Database& db);
// The great-circle distance between two airports in the airport data, in nautical miles; nullopt if either is missing.
std::optional<double> airportDistanceNm(db::Database& db, std::string_view fromIcao, std::string_view toIcao);

// The ship's limits (D-100), from its layout's SimBrief profile (D-304); nullopt if the layout has none yet.
std::optional<AirplaneLimits> airplaneLimits(db::Database& db, std::int64_t airplaneId);

struct NearestAirport {
    std::int64_t id = 0;
    std::string icao, name;
    double distanceM = 0;
};

// The imported airport closest to the position, at any distance (D-113); nullopt only with no airports.
std::optional<NearestAirport> nearestAirport(db::Database& db, double lat, double lon);

std::set<std::string> settledLogFlightIds(db::Database& db);  // every flight's log_flight_id

// The sum of every flight's block time, in hours (D-114); nullopt if the read failed.
std::optional<double> hoursFlown(db::Database& db);
// The block hours of the flights blocked in up to and including this one (milestone 17's progress card, D-263);
// nullopt when it isn't a settled flight.
std::optional<double> hoursFlownAsOf(db::Database& db, std::string_view logFlightId);
// Dave's hours from the flights that blocked in before `instant` (a background leg's admin fees, D-338).
std::optional<double> hoursFlownBefore(db::Database& db, std::string_view instant);
// The cash right after this flight settled: every ledger line up to its last money line (D-263). 0 when unknown.
Cents cashAfterFlight(db::Database& db, std::string_view logFlightId);

// A settled flight with its money, for the Flights screen and the summary (D-111).
struct FlightView {
    std::int64_t airplaneId = 0;                                        // the ship (D-304)
    std::string logFlightId, flightNumber, layoutName, typeCode, kind;  // kind: planned_flight's codes
    std::string origin, plannedDestination, arrival;                     // ICAO codes
    double originLat = 0, originLon = 0, arrivalLat = 0, arrivalLon = 0;
    std::string blockOutAt, blockInAt;  // UTC instants
    long long blockS = 0;
    int fuelOutLb = 0, fuelInLb = 0;
    std::string originParking;   // "Gate 23"; "" when none was named (D-148)
    std::string arrivalParking;  // "Gate E7"; "" when none was named (D-148)
    std::optional<double> distanceNm, maxAltFt;  // from flight_track (D-301); nullopt without a stored track
    std::vector<MoneyLine> income, costs;  // in the order they were posted (the preview's order)
    Cents totalCents = 0;
};

std::vector<FlightView> listFlights(db::Database& db);  // newest block in first
// One settled flight as listFlights reads it; nullopt if there's none with that log id.
std::optional<FlightView> flightByLogId(db::Database& db, std::string_view logFlightId);

}  // namespace blocktime
