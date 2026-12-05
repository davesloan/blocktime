// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The airline as the app sees it: one call opens the database, reads the config files and syncs the types, and then
// answers the screens' questions. Anything that goes wrong becomes a notice for the screens; the
// session still shows what the database holds.

#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "airline_config.h"
#include "airline_queries.h"
#include "catalog.h"
#include "gate_picker.h"
#include "journey_draft.h"
#include "journey_measure.h"
#include "journey_page.h"
#include "journey_store.h"
#include "loads.h"
#include "logbook.h"
#include "dates.h"
#include "money.h"
#include "sqlite_db.h"

namespace blocktime {

struct AirlinePaths {
    std::filesystem::path database, catalog, airlineConfig;
};

AirlinePaths defaultAirlinePaths();  // all in %LOCALAPPDATA%\BlockTime

class AirlineSession {
public:
    // Opens the database, reads the aircraft files and airline.yaml and, if they're valid, syncs the types. Nothing is
    // charged by the calendar: the lease is a line on each flight (D-284).
    static AirlineSession start(const AirlinePaths& paths, Date today);
    // start() without the first tick. The app settles a flown flight first, then calls tick().
    static AirlineSession open(const AirlinePaths& paths);

    // The minute tick: refreshes the notices. True if they changed. It charges nothing (D-284).
    bool tick(Date today);

    // The notices from start, plus those of the latest settle.
    const std::vector<std::string>& notices() const { return notices_; }

    std::vector<AirplaneView> airplanes();
    std::vector<LedgerView> ledger();
    Cents cash();
    double hoursFlown();  // Dave's, from the settled flights (D-114)
    Logbook logbook();    // Dave's pilot logbook (D-293); empty without a database or if the read failed
    std::vector<JourneyView> journeys();  // flying, paused, planned, complete (D-307); empty without a database
    // New Journey and Edit legs (D-307, D-312): the store's createJourney (created now) and updateJourney, with the
    // airline's code in front of a planned leg's number. Refused without a database.
    std::optional<std::int64_t> createJourney(const JourneyDraft& draft, std::string* error);
    bool updateJourney(std::int64_t journeyId, const JourneyDraft& draft, std::string* error);
    // A journey's flown legs' measurements, gaps filled with its type's fallbacks (D-307); empty if it isn't found.
    std::vector<LegMeasurement> journeyMeasurements(std::int64_t journeyId);
    // A journey's page facts (D-314), with the catalog and the given rates; nullopt if it isn't found.
    std::optional<JourneyPageFacts> journeyPage(std::int64_t journeyId, const Rates& rates, int onTimeMin = 15);
    std::string airlineName() const;  // "" without a valid airline.yaml
    std::string airlineIcao() const;  // "" without a valid airline.yaml
    std::string airlineCallsign() const;  // "" without a valid airline.yaml
    // The supported aircraft (D-243); empty if no aircraft file could be read.
    const Catalog& catalog() const;

    // What the arrival gate needs to know (D-147): the type's wingspan from the catalog, gate or ramp from the kind,
    // and the airline's preferred gates at the airport. nullopt for a type the catalog doesn't have.
    std::optional<GateContext> gateContext(const std::string& typeCode, FlightKind kind,
                                           const std::string& destinationIcao) const;

    // The open database for the planning code (planned_flight.h), or nullptr if it didn't open.
    db::Database* database() { return db_ ? &*db_ : nullptr; }

private:
    bool settle(Date today);  // refreshes the notices; nothing to write since D-284

    std::optional<db::Database> db_;
    std::optional<Catalog> catalog_;
    std::optional<AirlineConfig> config_;
    std::vector<std::string> startNotices_;
    std::vector<std::string> notices_;
};

}  // namespace blocktime
