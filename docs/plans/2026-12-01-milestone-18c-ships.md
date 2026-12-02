# Milestone 18c — Ships Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** one SimBrief profile and livery per layout, airplanes named "Ship N (layout)" by their `airplane_id`, no
registrations or tail numbers in BlockTime, the layout owning seats, holds, weights and limits, the 737-800 layouts
renamed Premium and Economy, and the 737-600 removed.

**Architecture:** a `layout` table (with `layout_cabin` and `layout_hold`) synced from the aircraft files at start like
`aircraft_type`, and a `simbrief_profile` row per layout; `airplane` keeps only its own state and lease rate. Migration
18 builds them from Dave's data, keeping every `airplane_id`. Core structs drop `registration` for `airplaneId` plus
the layout's name, and a ship's name is built by one function. The Qt models key airplanes by id; Add Aircraft starts
from the layout and asks for a screenshot only when the layout has no profile.

**Tech Stack:** C++20 (MSVC), SQLite through the sqlite3 C API, GoogleTest, Qt 6 / QML.

**Spec:** `docs/ships.md` (approved by Dave on 2026-12-01), D-304 and D-305 in `docs/decisions.md`. Read both.

## Global Constraints

- A ship's name is `Ship N (layout)`, N its `airplane_id`: "Ship 4 (737-800 Economy)". Where the layout is already on
  screen (a Fleet card under its layout line, the aircraft screen's title), just "Ship 4". Nothing new is stored.
- BlockTime never shows, stores or sends a registration or a tail number (Fin Number). No `reg=` in the SimBrief link.
- Layout names: `737-800 Premium` (was Two-class: 12 first, 148 economy, holds 7,846 / 9,799) and `737-800 Economy`
  (was All-economy). Every other layout keeps its name. `data/aircraft/pmdg-737-600.yaml` is deleted.
- A migration never renumbers airplanes: every `airplane_id` survives migration 18, and `airplane` has no
  `AUTOINCREMENT` (ids are never reused because rows are never deleted).
- History is facts (D-078): `flight`, `flight_cabin`, `flight_money_line`, the ledger and the event logs are not
  rewritten. Old event logs (D-224) still read.
- Database rules (CLAUDE.md): `STRICT`, `NOT NULL`, `CHECK`s, explicit `ON DELETE`, an index on every foreign key,
  migration 18 in a transaction, tests through every migration. `kAirlineSchemaVersion` becomes 18.
- No warnings at `/W4 /permissive- /utf-8`; `x64-debug` and `x64-release` both build and pass `ctest`; qmllint reports
  only ReplayBar's old info line. Dave runs the release build.
- QML only displays: every ship name and refusal text comes from C++ with a test.
- Version 0.25.0 (`project(blocktime VERSION 0.25.0 …)` in `CMakeLists.txt`).
- Before starting: D-302's work (the 737-800 Two-class seats, `blocktime-aircraft-data`) must be committed; if
  `git status` still shows it, commit it on its own first with its progress entry.

## Review Focus

1. **A leased ship whose layout has no profile** (an airplane leased before D-242 without an `airplane_simbrief` row,
   as in a dev database): Fly must say "Ship N needs its layout's SimBrief profile: use New screenshot on the aircraft
   screen.", not crash or open an empty form. Test in Task 4 (`Ships.LeasedShipWithoutProfile`).
2. **New screenshot on one ship while another ship of the same layout has the planned flight**: refused, since it would
   change the flight's limits under the dispatch report. Test in Task 4 (`Ships.RereadRefusedWhileLayoutHasPlannedFlight`).
3. **A layout dropped from the aircraft files that ships still use** (returned ships of a removed type): the start-up
   sync keeps the referenced `layout` row and its last cabins and holds, and doesn't fail start-up. Test in Task 4
   (`Ships.SyncKeepsLayoutsInUse`).
4. **Old event logs** with `registration` in `flight_accepted` alongside new ones with `airplane_id`: replay, debrief
   and settling read both. Test in Task 6 (`FlightTracker.AcceptedMarkerOldAndNew`).
5. **A first lease whose screenshot's Internal ID is already another layout's profile**: refused with "SimBrief airframe
   X is already the 777-300ER Standard's profile." Test in Task 4 (`Ships.ProfileIdUsedByAnotherLayout`).

---

### Task 1: Ship names in the core structs

No schema change: the columns stay until Task 4; the core stops reading `registration` and `tail_number`.

**Files:**
- Create: `src/ship_name.h`
- Modify: `src/planned_flight.h`, `src/planned_flight.cpp`, `src/airline_queries.h`, `src/airline_queries.cpp`,
  `src/logbook.h`, `src/logbook.cpp`, `src/leasing.cpp` (refusal texts), `src/settlement_coordinator.*`,
  `src/flight_match.h`, `src/review_writer.*`, and the other core files that carry `registration` only for display
- Test: `tests/ship_name_test.cpp` (new, add to `blocktime-tests` in `CMakeLists.txt`), `tests/logbook_test.cpp`,
  `tests/planned_flight_test.cpp`, `tests/airline_session_test.cpp`, `tests/test_airline.h`

**Interfaces:**
- Produces:
  - `std::string shipName(std::int64_t airplaneId, std::string_view layoutName)` → `"Ship 4 (737-800 Economy)"`
  - `std::string shipLabel(std::int64_t airplaneId)` → `"Ship 4"`
  - `FlightAirplane`: `registration` removed; `layoutName` added (from `airframe_name` until Task 4);
    `loadFlightAirplane(db::Database&, std::int64_t airplaneId)` replaces the registration overload
  - `AirplaneView`: `registration` and `tailNumber` removed; `airframeName` renamed `layoutName`;
    `listAirplanes` orders by `airplane_id`
  - `FlightView`: `registration` replaced by `std::int64_t airplaneId` and `std::string layoutName`
  - `LedgerView::text`: `"Ship 1 KBFI–KSAN · Lease"`
  - `LongestFlight`: `registration` replaced by `airplaneId` and `layoutName`

- [ ] **Step 1: Write the failing tests**
  - `ShipName.Formats`: `shipName(4, "737-800 Economy") == "Ship 4 (737-800 Economy)"`; `shipLabel(12) == "Ship 12"`.
  - `Logbook.LongestNamesTheShip`: with the seeded airline, the longest flight's `airplaneId` and `layoutName` are the
    airplane's, and `shipName(...)` of them is what `FleetModel::longestAirplane` will show in Task 2.
  - `PlannedFlight.LoadsByAirplaneId`: `loadFlightAirplane(db, id)` returns the seeded airplane with its `layoutName`;
    an unknown id or a returned airplane gives `nullopt`.
  - `PlannedFlight.RefusalsNameTheShip`: `checkDestination` to the origin says `"Ship 1 is already at KBFI."`; a short
    runway names `"Ship 1"` in the same sentence it named the registration before.
  - Update `tests/test_airline.h` helpers to return airplane ids instead of registrations.
- [ ] **Step 2: Run them to see them fail:** `ctest --preset x64-debug -R "ShipName|Logbook|PlannedFlight"` → fail to
  build (no `ship_name.h`).
- [ ] **Step 3: Implement** `ship_name.h` (inline functions), then replace every display use of `registration` in the
  core with `shipLabel`/`shipName`. Keep the SQL reading `airframe_name` for `layoutName`; stop selecting
  `registration` and `tail_number` (except leasing's uniqueness checks, which Task 4 removes).
- [ ] **Step 4: Run** `ctest --preset x64-debug` → the core tests pass (Qt tests may not build until Task 2; build
  `blocktime-tests` only: `cmake --build --preset x64-debug --target blocktime-tests`).
- [ ] **Step 5: Commit** "Ships named by airplane id in the core (D-304)".

### Task 2: The screens show ships and key airplanes by id

**Files:**
- Modify: `src/fleet_model.*`, `src/aircraft_model.*`, `src/dispatch_model.*`, `src/add_aircraft_model.*` (the
  `leased` signal only), `src/flight_list_model.*`, `src/ledger_model.h`, `src/your_flight_model.*`,
  `src/recorder_bridge.h`, `src/app_main.cpp`, `qml/FleetPage.qml`, `qml/FleetCard.qml`, `qml/AircraftPage.qml`,
  `qml/FlightCard.qml`, `qml/Main.qml`, `docs/notes/qt-setup.md` (`--fly`)
- Test: `tests/qt_models_test.cpp`

**Interfaces:**
- Consumes: Task 1's `shipName`, `shipLabel`, `loadFlightAirplane(db, airplaneId)`, `AirplaneView`, `FlightView`.
- Produces (QML-facing):
  - `FleetModel::airplaneIdAt(int row) -> int` (0 for no such row) replaces `registrationAt`; the card role
    `registration` becomes `ship` ("Ship 4"); `longestAirplane` is `shipName(...)`
  - `AircraftModel::open(int airplaneId) -> bool`; property `ship` ("Ship 4") replaces `registration`; the tail number
    property and row are removed
  - `DispatchModel::openForAirplane(int airplaneId) -> bool`; property `ship` replaces `registration`; the Load card
    reads `"LOAD · Ship 4 · B738 · passenger"`
  - `AddAircraftModel::leased(int airplaneId)`
  - Signals `flyRequested(int airplaneId)`, `turnaroundRequested(int airplaneId)`
  - `FlightCard`'s line: `"Ship 4 · B738 · 1:25 block"`
  - `--fly <ship number>` replaces `--fly <registration>`

- [ ] **Step 1: Write the failing tests** in `qt_models_test.cpp`:
  - `FleetModel.CardsNameShips`: a seeded airline's first card has `ship == "Ship 1"`, `airplaneIdAt(0) == 1`,
    `airplaneIdAt(99) == 0`.
  - `FleetModel.LongestAirplaneIsTheShip`: `longestAirplane()` is `"Ship 1 (737-800 Two-class)"` with the seeds as
    they are in this task (Task 3 renames the layout and this expectation).
  - `DispatchModel.OpensByAirplaneId`: `openForAirplane(1)` is true; `openForAirplane(99)` is false; the load card
    title starts `"LOAD · Ship 1 · "`.
  - `AircraftModel.TitleIsTheShip`: after `open(1)`, `ship() == "Ship 1"`; the return question is `"Return Ship 1?"`.
  - `FlightListModel.LineNamesTheShip`: a settled flight's line starts `"Ship 1 · "`.
  - Update every existing test that passed a registration.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R "FleetModel|DispatchModel|AircraftModel|FlightListModel"` → fail.
- [ ] **Step 3: Implement** the models, then the QML (FleetCard's second line, AircraftPage's title, drop prompt and
  Return texts, FlightCard's line, Main.qml's handlers). `app_main.cpp` parses `--fly` as an integer.
- [ ] **Step 4: Run** `cmake --build --preset x64-debug` and `ctest --preset x64-debug` → all pass;
  `cmake --build --preset x64-debug --target blocktime-app_qmllint` → only ReplayBar's info line. Check by eye:
  `BlockTime.exe --demo --grab --page 2` shows "Ship N" on the cards.
- [ ] **Step 5: Commit** "The screens show ships and open airplanes by id (D-304)".

### Task 3: The aircraft files: Premium, Economy, no 737-600

**Files:**
- Delete: `data/aircraft/pmdg-737-600.yaml`
- Modify: `data/aircraft/pmdg-737-800.yaml` (the two layout names), `src/catalog.h` (comment examples, D-082 note),
  `qml/Theme.qml` (any layout name in a comment or sample)
- Test: `tests/catalog_test.cpp`, `tests/fleet_rules_test.cpp`, `tests/leasing_test.cpp`, `tests/airline_db_test.cpp`,
  `tests/money_reset_test.cpp`, `tests/qt_models_test.cpp`, `tests/test_airline.h`

**Interfaces:**
- Produces: catalog layouts `"737-800 Premium"` and `"737-800 Economy"`; no type `"737-600"`.

- [ ] **Step 1: Write the failing tests** in `catalog_test.cpp`:
  - `AircraftFiles.Shipped737800LayoutsArePremiumAndEconomy`: `catalog.airframe("737-800 Premium")` has 12 first and
    148 economy and holds 7,846 / 9,799; `catalog.airframe("737-800 Economy")` exists; `catalog.airframe("737-800
    Two-class")` and `catalog.airframe("737-800 All-economy")` are null.
  - `AircraftFiles.No737600`: `catalog.type("737-600") == nullptr` and no layout's `typeCode` is `"737-600"`.
  - Rename D-302's `AircraftFiles.Shipped737800TwoClassIsDavesLayout` into the first test; replace the old 737-600
    assertion at `catalog_test.cpp:76`.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R AircraftFiles` → fail.
- [ ] **Step 3: Implement:** rename the layouts, delete the file, and update every test seed and expectation that
  named the old layouts (`grep -rn "Two-class\|All-economy\|737-600" tests src qml`). Migration 16's frozen
  `CASE t.code WHEN '737-600'` literal in `airline_db.cpp` stays as it is.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "737-800 Premium and Economy; the 737-600 removed (D-304)".

### Task 4: Migration 18 — layouts and SimBrief profiles own the airplane's description

**Files:**
- Modify: `src/airline_db.cpp` (migration 18), `src/airline_db.h` (`kAirlineSchemaVersion = 18`), `src/leasing.h`,
  `src/leasing.cpp`, `src/planned_flight.cpp`, `src/airline_queries.cpp`, `src/aircraft_model.cpp` (its SQL),
  `src/money_reset.cpp` only if it doesn't build (its migration-16 step must keep reading the schema-16 tables),
  `src/fleet_rules.h` (`SimbriefReading` loses `registration` and `finNumber`), `src/airframe_read.cpp` and
  `src/airframe_main.cpp` (stop asking Claude for the registration and Fin Number), `src/app_main.cpp` (call the
  layout sync after `syncCatalogTypes`)
- Test: `tests/ships_test.cpp` (new), `tests/airline_db_test.cpp`, `tests/leasing_test.cpp`,
  `tests/airframe_read_test.cpp`, `tests/test_airline.h`

**Schema 18** (write it into `docs/database.md` in Task 7):

```sql
CREATE TABLE layout (
  layout_id INTEGER PRIMARY KEY,
  aircraft_type_id INTEGER NOT NULL REFERENCES aircraft_type ON DELETE RESTRICT,
  name TEXT NOT NULL UNIQUE CHECK (name <> '')
) STRICT;
CREATE INDEX layout_aircraft_type ON layout (aircraft_type_id);
CREATE TABLE layout_cabin (
  layout_id INTEGER NOT NULL REFERENCES layout ON DELETE CASCADE,
  cabin_class TEXT NOT NULL CHECK (cabin_class IN ('economy', 'business', 'first')),
  seats INTEGER NOT NULL CHECK (seats > 0),
  PRIMARY KEY (layout_id, cabin_class)
) STRICT;
CREATE TABLE layout_hold (
  layout_id INTEGER NOT NULL REFERENCES layout ON DELETE CASCADE,
  hold TEXT NOT NULL CHECK (hold IN ('forward', 'aft', 'bulk', 'main_deck')),
  share_lb INTEGER NOT NULL CHECK (share_lb > 0),   -- the file's share of Max Cargo
  ratio INTEGER NOT NULL CHECK (ratio > 0),
  PRIMARY KEY (layout_id, hold)
) STRICT;
CREATE TABLE simbrief_profile (
  layout_id INTEGER PRIMARY KEY REFERENCES layout ON DELETE CASCADE,
  simbrief_airframe_id TEXT NOT NULL UNIQUE CHECK (simbrief_airframe_id <> ''),
  read_at TEXT NOT NULL,           -- same GLOB check as airplane_simbrief's
  base_type TEXT NOT NULL CHECK (base_type <> ''),
  max_passengers INTEGER NOT NULL CHECK (max_passengers >= 0),
  empty_weight_lb INTEGER NOT NULL CHECK (empty_weight_lb > 0),
  mzfw_lb INTEGER NOT NULL CHECK (mzfw_lb > empty_weight_lb),
  mtow_lb INTEGER NOT NULL CHECK (mtow_lb > 0),
  max_fuel_lb INTEGER NOT NULL CHECK (max_fuel_lb > 0),
  max_cargo_lb INTEGER NOT NULL CHECK (max_cargo_lb > 0),
  min_runway_ft INTEGER NOT NULL CHECK (min_runway_ft > 0),
  mlw_lb INTEGER NOT NULL CHECK (mlw_lb > 0),
  passenger_weight_lb INTEGER NOT NULL CHECK (passenger_weight_lb > 0),
  bag_weight_lb INTEGER NOT NULL CHECK (bag_weight_lb >= 0)
) STRICT;
```

`airplane` is rebuilt (`rebuild = true`) without `registration`, `tail_number`, `simbrief_airframe_id` and
`airframe_name`, with `layout_id INTEGER NOT NULL REFERENCES layout ON DELETE RESTRICT` (indexed), keeping every
other column, every `airplane_id` and the other indexes. `airplane_cabin`, `airplane_hold`, `airplane_limits` and
`airplane_simbrief` are dropped. Max payload is `mzfw_lb − empty_weight_lb`; each hold's limit is
`holdsForMaxCargo(layout holds, max_cargo_lb)`, as today.

**The migration's data steps, in order:**
1. Insert a `layout` row for each distinct `airframe_name` in `airplane`, renamed `737-800 Two-class` →
   `737-800 Premium` and `737-800 All-economy` → `737-800 Economy`, with the airplane's `aircraft_type_id`.
2. Copy cabins and holds into `layout_cabin` / `layout_hold` from the newest airplane (highest `airplane_id`) of each
   layout, holds' `share_lb` from that airplane's `airplane_hold.max_lb` (the start-up sync overwrites both from the
   files right after).
3. Insert a `simbrief_profile` per layout from its newest **leased** airplane that has an `airplane_simbrief` and an
   `airplane_limits` row (`simbrief_airframe_id` from `airplane`). Returned ships' rows are dropped with the tables.
4. Rebuild `airplane` with `layout_id`, drop the four tables.
5. `DELETE FROM aircraft_type WHERE code = '737-600' AND NOT EXISTS (SELECT 1 FROM layout l WHERE l.aircraft_type_id = aircraft_type.aircraft_type_id)`.

**Interfaces:**
- Consumes: Task 1's structs (no `registration`), Task 3's layout names.
- Produces:
  - `bool syncCatalogLayouts(db::Database&, const Catalog&, std::string* error)`: upserts every catalog layout by name
    and replaces its cabins and holds; a `layout` row missing from the files is kept untouched.
  - `std::optional<std::int64_t> layoutId(db::Database&, std::string_view name)`
  - `bool layoutHasProfile(db::Database&, std::int64_t layoutId)`
  - `LeaseRequest::reading` becomes `std::optional<SimbriefReading>`: required when the layout has no profile, refused
    when it has one ("The 737-800 Economy already has its SimBrief profile.")
  - `RereadPlan planReread(db::Database&, const Catalog&, std::int64_t airplaneId, const SimbriefReading&)` and
    `std::string applyReread(db::Database&, const Catalog&, std::int64_t airplaneId, const SimbriefReading&, std::string_view readAt)`:
    the layout parameter is gone; they compare with and write the ship's layout's profile
  - `writeHolds` and `writeLimits` are removed; `writeSimbriefValues` becomes
    `bool writeProfile(db::Database&, std::int64_t layoutId, const std::string& internalId, const SimbriefReading&, std::string_view readAt, std::string& error)`
    (an upsert)
  - `loadFlightAirplane` reads cabins, holds and limits through the layout and its profile; `nullopt` when the layout has
    no profile

- [ ] **Step 1: Write the failing tests** in `tests/ships_test.cpp`:
  - `Ships.MigrationKeepsIdsAndSeedsProfiles`: build schema 17 (`migrateAirlineDatabaseTo(db, 17)`) with five
    airplanes (ids 1–5: a returned BBJ2 VIP with an `airplane_simbrief` row, a leased 777-300ER Standard, a returned
    and a leased `737-800 All-economy`, a leased `737-800 Two-class`) and a flight on airplane 1; migrate to 18. Expect:
    ids 1–5 unchanged with their flights; layouts `737-800 Economy` and `737-800 Premium` exist and `Two-class` doesn't;
    `simbrief_profile` has 3 rows (777-300ER Standard, Economy from airplane 4, Premium) and none for the BBJ2;
    `PRAGMA foreign_key_check` is empty; `airplane` has no `registration` column.
  - `Ships.MigrationDrops737600WhenUnused`: after migrating, `SELECT COUNT(*) FROM aircraft_type WHERE code = '737-600'`
    is 0.
  - `Ships.SyncKeepsLayoutsInUse` (Review Focus 3): a ship on a layout the catalog no longer has; `syncCatalogLayouts`
    returns true and the layout row and its cabins are still there.
  - `Ships.FirstLeaseWritesTheProfile`: leasing a 777-300ER Standard with a reading creates its profile; a second lease
    of that layout with `reading = nullopt` succeeds and both ships load the same limits.
  - `Ships.SecondLeaseWithReadingIsRefused`: refusal text "The 777-300ER Standard already has its SimBrief profile.".
  - `Ships.FirstLeaseWithoutReadingIsRefused`: refusal "Drop the 777-300ER Standard's SimBrief profile screenshot
    first.".
  - `Ships.ProfileIdUsedByAnotherLayout` (Review Focus 5): refusal "SimBrief airframe 730097_1 is already the
    737-800 Economy's profile.".
  - `Ships.RereadUpdatesEveryShip`: two ships of one layout; `applyReread` on ship A with a new bag weight → both ships'
    `loadFlightAirplane(...)->limits.bagWeightLb` change.
  - `Ships.RereadRefusesWrongSeats`: Max Passengers 184 on a Premium ship → "SimBrief's Max Passengers is 184, but the
    737-800 Premium has 160 seats.".
  - `Ships.RereadRefusedWhileLayoutHasPlannedFlight` (Review Focus 2): ship B of the layout has the planned flight; reread
    on ship A → "Ship B has a flight planned on this layout. Settle or cancel it first." (with B's `shipLabel`).
  - `Ships.LeasedShipWithoutProfile` (Review Focus 1): a leased ship whose layout has no profile → `loadFlightAirplane`
    is `nullopt` and `flyRefusal(db, id)` (new, `planned_flight.h`) is "Ship N needs its layout's SimBrief profile: use
    New screenshot on the aircraft screen.".
  - `AirlineDb.Schema18ForeignKeysIndexed`: every foreign key column of the new tables is the first column of an index
    (extend the existing check).
  - Update `leasing_test.cpp` and `airframe_read_test.cpp` for the removed fields.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R "Ships|AirlineDb|Leasing|AirframeRead"` → fail.
- [ ] **Step 3: Implement** migration 18 (SQL with `rebuild = true`; the data steps can be SQL or a C++ `step`),
  `syncCatalogLayouts`, the new leasing and reread, and the readers. `DispatchModel` shows `flyRefusal` when Fly is
  pressed on a ship without a profile.
- [ ] **Step 4: Run** `cmake --build --preset x64-debug` and `ctest --preset x64-debug` → all pass, including
  `MigratingTwiceIsANoOp` and the every-migration tests.
- [ ] **Step 5: Commit** "Migration 18: layouts and SimBrief profiles; airplanes keep only their own state (D-304,
  D-305)".

### Task 5: Add Aircraft and New screenshot on layouts

**Files:**
- Modify: `src/add_aircraft_model.*`, `src/aircraft_model.*`, `qml/AddAircraftPage.qml`, `qml/AircraftPage.qml`
- Test: `tests/qt_models_test.cpp`

**Interfaces:**
- Consumes: Task 4's `LeaseRequest`, `layoutHasProfile`, `planReread`/`applyReread`.
- Produces:
  - `AddAircraftModel` starts at state `"pick"`: `layouts` lists every catalog layout `{name, detail, hasProfile}`,
    detail `"160 seats · profile read 2026-12-01"` or `"160 seats · needs a SimBrief screenshot"` (freighters:
    `"Freighter · …"`). Setting `layoutIndex` to a layout with a profile goes to state `"ready"` (flight number,
    delivery, Lease); to one without goes to `"empty"` (today's screenshot drop, then `"reading"`, `"read"`,
    `"failed"`). The read fields no longer include Civil Registration or Fin Number. The seat check compares with the
    picked layout.
  - `AircraftModel`: the layout picker for New screenshot goes; its drop prompt is `"Drop the 737-800 Economy's
    SimBrief profile screenshot here. It updates every ship of this layout."`; the SimBrief row shows the layout's
    profile ID.

- [ ] **Step 1: Write the failing tests:**
  - `AddAircraftModel.StartsWithLayouts`: after `clear()`, `state() == "pick"` and the 737-800 Economy entry has
    `hasProfile == false` on an airline with no profiles.
  - `AddAircraftModel.LayoutWithProfileNeedsNoScreenshot`: with a profile seeded for 777-300ER Standard, picking it gives
    `state() == "ready"`, `refusal() == ""`, and `lease()` emits `leased(id)` with a new id one above the highest.
  - `AddAircraftModel.LayoutWithoutProfileAsksForScreenshot`: picking 737-800 Premium gives `state() == "empty"` and
    `refusal()` is "Drop the 737-800 Premium's SimBrief profile screenshot first.".
  - `AddAircraftModel.FieldsHaveNoRegistration`: after a read, no field has key `registration` or `fin`.
  - `AircraftModel.NewScreenshotPromptNamesTheLayout`: the prompt text above.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R "AddAircraftModel|AircraftModel"` → fail.
- [ ] **Step 3: Implement** the models and the QML (the layout list as the form's first card; the screenshot card shown
  only in `"empty"`/`"reading"`/`"read"`/`"failed"`).
- [ ] **Step 4: Run** `ctest --preset x64-debug`, qmllint, and grab Add Aircraft in `--demo` (`--grab --page 2`, then
  Add Aircraft) to check the layout list by eye.
- [ ] **Step 5: Commit** "Add Aircraft starts from the layout; a screenshot only for its first ship (D-304)".

### Task 6: The SimBrief import check and the event log

**Files:**
- Modify: `src/simbrief.h`, `src/simbrief.cpp`, `src/dispatch_model.cpp`, `src/flight_tracker.h`,
  `src/flight_tracker.cpp`, `src/feed_text.cpp`, `docs/recorder.md` (the `flight_accepted` row)
- Test: `tests/simbrief_test.cpp`, `tests/flight_tracker_test.cpp`, `tests/flight_session_test.cpp`

**Interfaces:**
- Produces: `PlanKey` loses `registration` and gains `std::string layoutName`; `flight_accepted` data is
  `{planned_flight_id, planned_at, airplane_id, origin, destination, at_block_out}`.

- [ ] **Step 1: Write the failing tests:**
  - `Simbrief.PlanFromAnotherProfile`: `planMismatch` with a different airframe ID says "The latest SimBrief plan isn't
    for the 737-800 Economy's SimBrief profile.".
  - `Simbrief.PlanRegistrationIgnored`: a plan whose registration differs from anything BlockTime knows, with the
    right airframe ID, gives no mismatch.
  - `FlightTracker.AcceptedMarkerHasAirplaneId`: the marker's data has `airplane_id` (an integer) and no
    `registration`.
  - `FlightTracker.AcceptedMarkerOldAndNew` (Review Focus 4): a flight read from `tests/data/flight-kbfi-kpdx` (old
    marker with `registration`) and one written now both give the same block out, block in and phases as before.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R "Simbrief|FlightTracker|FlightSession"` → fail.
- [ ] **Step 3: Implement.** The feed's line for `flight_accepted` names the ship from `airplane_id`, and says nothing
  about the registration for old lines.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "The import check matches the layout's profile; flight_accepted carries the airplane id
  (D-305)".

### Task 7: Dave's airline, the docs and the release

**Files:**
- Modify: `tests/ships_test.cpp` (the disabled real-data test), `CMakeLists.txt` (0.25.0), `README.md` (upgrade step),
  `docs/design.md` §3, `docs/fleet.md`, `docs/database.md` (schema 18 and its diagram), `docs/dispatch.md` (Load card,
  import check), `docs/roadmap.md` (18c done), `docs/progress.md`

- [ ] **Step 1: Write** `Ships.DISABLED_DavesAirlineCopy` (pattern of `MoneyReset.DISABLED_DavesAirlineCopy`, env
  `BLOCKTIME_SHIPS_DB`, refusing Dave's own folder). On a copy of Dave's airline (schema 17) it expects:
  - airplanes 1–7 with flight counts 6, 2, 1, 2, 0, 2, 2;
  - leased ships 4 (`737-800 Economy`), 6 (`777-300ER Standard`), 7 (`737-800 Premium`);
  - three profiles with Internal IDs `730097_1795908815588`, `730097_1795910862721`, `730097_1796154664395`;
  - no profile for `737-800 BBJ2 VIP`;
  - the logbook's longest is airplane 2, `"Ship 2 (777-300ER Standard)"`;
  - `cashCents` unchanged from before the migration.
- [ ] **Step 2: Run it** on a copy (`copy %LOCALAPPDATA%\BlockTime\blocktime.db` to the scratchpad; never the file
  itself) → pass. Then run the debug app with `--demo --grab --page 2` on the migrated copy to see Ships 4, 6 and 7.
- [ ] **Step 3: Update the docs** listed above, and `README.md`'s upgrade step: after 0.25.0's first start, check that
  each of the three SimBrief profiles' registration is its livery's default (or make new shared profiles and use New
  screenshot on one ship of each layout).
- [ ] **Step 4: Build both presets and run every test:** `cmake --build --preset x64-debug`, `ctest --preset x64-debug`,
  `cmake --build --preset x64-release`, `ctest --preset x64-release` → no warnings, all pass; qmllint clean.
- [ ] **Step 5: Code review** (`superpowers:requesting-code-review`, then `superpowers:receiving-code-review`): a fresh
  reviewer reads the whole milestone against `docs/ships.md`.
- [ ] **Step 6: Progress entry** in `docs/progress.md` with "On your next flight you should see": Fleet's cards read
  "Ship 4", "Ship 6", "Ship 7" under their layouts; Add Aircraft offers the 737-800 Economy without a screenshot; the
  SimBrief link opens the layout's profile and SayIntentions leaves the sim's registration alone; the logbook's
  longest reads "Ship 2 (777-300ER Standard)".
- [ ] **Step 7: Commit** "0.25.0: milestone 18c, ships (D-304, D-305)" and push `main` (D-121).
