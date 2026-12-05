// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The rotation engine (docs/rotations.md "Ships and the engine", D-330, D-331, D-338): moves every rotation ship to
// now. Each ship, read from the database every time, has one next event: dispatch its day, depart its next leg (or
// drop it in the curfew), settle its flying leg, or leave its rotation. The earliest due event of any ship goes first
// (ties to the lower ship number), each in its own transaction, so one call over three days writes the same rows as
// a call every minute: live running and catch-up are one calculation. Plain C++; the app runs it on a worker thread.

#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>

#include "catalog.h"
#include "rates.h"
#include "rotation_config.h"
#include "rotation_facts.h"
#include "sqlite_db.h"

namespace blocktime {

struct EngineStep {
    int daysMade = 0, legsDeparted = 0, legsSettled = 0, legsDropped = 0, shipsFreed = 0;
    bool changed() const { return daysMade + legsDeparted + legsSettled + legsDropped + shipsFreed > 0; }
};

class RotationEngine {
public:
    RotationEngine(db::Database& db, const Catalog& catalog);

    // Applies every event due at or before `now`. nullopt (with `error`) when a write failed: that event's
    // transaction rolled back, and the next call tries it again. Rates and config are the caller's, read once a call.
    std::optional<EngineStep> advanceTo(std::chrono::sys_seconds now, const Rates& rates, const RotationConfig& config,
                                        std::string* error);

    // Tests: returning true fails a settle just before the airplane moves, to prove it's one transaction.
    std::function<bool()> failBeforeAirplaneMove;

private:
    const RotationFacts* facts(std::int64_t journeyId);

    db::Database& db_;
    const Catalog& catalog_;
    std::map<std::int64_t, std::optional<RotationFacts>> facts_;  // per journey, read once per engine
};

}  // namespace blocktime
