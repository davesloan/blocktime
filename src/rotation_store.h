// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Rotations in the database (docs/rotations.md, D-328, D-338): a complete journey with ships assigned, at most one
// fewer than its legs. Assign, pause, resume and remove a ship; the belly cargo option. The engine
// (rotation_engine.h) flies the ships; this file only records who is on which rotation.

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "sqlite_db.h"

namespace blocktime {

enum class RotationShipState { Active, Paused, Removing };

struct RotationShip {
    std::int64_t airplaneId = 0;
    std::string label, airportIcao;  // "Ship 3", where it is now
    RotationShipState state = RotationShipState::Active;
};

struct RotationView {
    std::int64_t journeyId = 0;
    std::string name;
    bool complete = false;                              // only a complete journey can be a rotation
    bool bellyCargo = true, offersBellyCargo = false;   // offered for passenger (airliner) layouts only
    int maxShips = 0;                                   // legs − 1
    std::vector<RotationShip> ships;                    // by ship number
};

// Any journey (the page shows the section only when complete); nullopt if it doesn't exist.
std::optional<RotationView> loadRotation(db::Database& db, std::int64_t journeyId);
// The journey whose rotation the ship is on, paused or not.
std::optional<std::int64_t> rotationOfAirplane(db::Database& db, std::int64_t airplaneId);
// Ships that may be assigned: the layout's, in the fleet, delivered, on no journey or rotation, no planned flight,
// parked where one of its non-connecting legs starts. By id. Empty when the journey isn't complete or is full.
std::vector<std::int64_t> shipsThatCanJoin(db::Database& db, std::int64_t journeyId);

// `now`: a UTC instant, the ship's active_since (assigning or resuming plans its day at once, D-329).
bool assignShip(db::Database& db, std::int64_t journeyId, std::int64_t airplaneId, std::string_view now,
                std::string* error);
bool pauseShip(db::Database& db, std::int64_t airplaneId, std::string* error);
bool resumeShip(db::Database& db, std::int64_t airplaneId, std::string_view now, std::string* error);
// Marks it removing: it leaves the rotation where it parks after its current leg (the engine frees it).
bool removeShip(db::Database& db, std::int64_t airplaneId, std::string* error);
bool setBellyCargo(db::Database& db, std::int64_t journeyId, bool on, std::string* error);

// "" when Dave may fly the ship; else "Ship 3 flies West Coast Hops: pause it on the rotation's page to fly it
// yourself." (an active or removing ship).
std::string rotationFlyRefusal(db::Database& db, std::int64_t airplaneId);
// "" when the ship is on no rotation; else "Ship 3 flies the rotation West Coast Hops." (journeys, assigning).
std::string onRotationRefusal(db::Database& db, std::int64_t airplaneId);

// "West Coast Hops'" or "Mountain Loop's".
std::string possessive(std::string_view name);

}  // namespace blocktime
