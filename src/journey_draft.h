// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey as New Journey and Edit legs hold it before it's saved (docs/journeys.md, D-307, D-312): one check behind
// the form's preview, createJourney and updateJourney. It reads the database and the catalog and never writes.

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "catalog.h"
#include "journey_rules.h"
#include "sqlite_db.h"

namespace blocktime {

struct JourneyDraft {
    std::optional<std::int64_t> journeyId;  // set when editing
    std::string name, layoutName, startIcao;
    int firstFlightNumber = 0;
    SkippedDigits skip;
    struct Leg {
        std::string destinationIcao;
        bool connecting = false;
        std::optional<std::int64_t> legId;  // an existing journey_leg (editing)
    };
    std::vector<Leg> legs;
};

struct DraftLeg {
    std::string originIcao, destinationIcao, destinationName;  // name "" when unknown
    bool known = false;     // the destination is in the airport data (and so is the origin)
    double distanceNm = 0;  // 0 when not known
    double courseDeg = 0;   // 0 when not known
    std::string flightNumber;  // "" until it can be given
    bool locked = false;       // flown or planned (editing)
    std::string warning;       // "" or the range / runway / unknown-airport text
};

struct DraftCheck {
    std::vector<DraftLeg> legs;
    JourneyCheck rules;                 // over the legs as typed; totalNm counts known legs only
    std::vector<std::string> refusals;  // name, layout, numbers, locked legs; in that order
    bool ok() const;                    // rules.ok() && refusals.empty() && every leg known
};

// catalog may be nullptr (no range warnings). Reads only; never writes.
//
// Numbers: with no leg locked, every leg from the starting number in leg order. Editing with locked legs (flown, or
// the planned one), those keep their numbers and must be one run in loop order (D-309); the others are numbered in
// loop order from the leg after the run, wrapping, each above the one before, the first above the run's last
// (D-312). Numbering stops at the first leg that isn't known. A number clashes with another journey's leg, a ship's
// free-flight number or a planned flight's number; never with this journey's own unlocked legs or planned leg.
DraftCheck checkDraft(db::Database& db, const Catalog* catalog, const JourneyDraft& draft);

// "" when the draft can be saved; else why not, as createJourney has always said it: an unknown airport, the rules
// (legs, loop, leg 1, distance), then the first refusal.
std::string draftRefusal(const DraftCheck& check, const JourneyDraft& draft);

}  // namespace blocktime
