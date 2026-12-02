# Milestone 19a — Journeys: the Foundation Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** everything under the Journeys screens: the tables, the rules and flight numbers, starting, pausing,
resuming and deleting a journey, flying a leg at full (or carried) load from the Fleet card's Continue Journey,
SimBrief's passenger cuts on journey legs, linking a settled flight to its leg (with diversions pausing the
journey), every leg's measurements with GSX gaps filled, and an empty Journeys page in the sidebar for 19b and 19c.

**Architecture:** approach A of `docs/journeys.md`: `journey`, `journey_leg` and `journey_skipped_digit` hold the
plan; `journey_leg_flight` links a flown leg to its settled `flight`; `planned_flight_journey_leg` marks a planned
flight as a journey leg. No existing table changes. A journey's state and next leg are derived, never stored. Pure
rules (`journey_rules.h`) and measurements (`journey_measure.h`) are plain functions with tests; the database calls are
in `journey_store.h`. Planning, the import and settling learn about journey legs through `PlannedFlightView` and
`NewPlannedFlight`.

**Tech Stack:** C++20 (MSVC), SQLite through the sqlite3 C API, GoogleTest, Qt 6 / QML.

**Spec:** `docs/journeys.md` (approved by Dave on 2026-12-01), D-307 and D-308 in `docs/decisions.md`. Read both, and
the mockup `docs/mockups/m19-journeys.html` for the screens 19b and 19c build on this.

## Global Constraints

- A journey: **at least 4 legs**, **at least 2,000 nm** (sum of great-circle legs), the last leg **ends at the start
  airport**, leg 1 **not connecting**. One layout. Airports may repeat.
- Journey leg flight numbers: **3 or 4 digits, no letters** (100–9999), unique across all journey legs and never a
  ship's free-flight number or a free flight's number. Odd for an initial true great-circle course of **000–179.999°**,
  even for **180–359.999°**; never ending in a skipped digit; each leg's number above the previous leg's. Free flights
  keep D-102's 1–4 digits.
- Ranges fully loaded (`max_range_nm`): 737-800 (Premium, Economy) and 737-800 BCF **2,900**; BBJ2 **5,500**;
  777-200ER **7,000**; 777-300ER **7,350**; 777F **4,900**.
- GSX fallback minutes (`ground_min`), 737 family (737-800, BCF, BBJ2): catering **5**, refuelling **5**, boarding
  **10**, deboarding **8**; 777 family: catering **5**, refuelling **8**, boarding **20**, deboarding **10** (D-308,
  Proposed: values in the aircraft files only, easy to change).
- Full load: `fullLoads()` (D-215) for passenger and cargo kinds; a BBJ2 journey leg is `vip` with every seat (D-308).
- History is facts (D-078): `flight` and its child rows are never updated; a journey only points at them. Deleting a
  journey never deletes a flight.
- Database rules (CLAUDE.md): `STRICT`, `NOT NULL` by default, `CHECK`s, explicit `ON DELETE`, an index on every
  foreign key, migration 19 in one transaction, `kAirlineSchemaVersion` 19, tests through every migration. The
  automatic `blocktime.before-schema-19.db` backup comes from `openAirlineDatabase` as before.
- Settling a journey leg (the link, a diversion's pause, the last leg's release) is in `settleFlight`'s transaction.
- No warnings at `/W4 /permissive- /utf-8`; `x64-debug` and `x64-release` build and pass `ctest`; qmllint reports
  only ReplayBar's old info line. Dave runs the release build.
- QML only displays: every text and refusal comes from C++ with a test.
- Version **0.26.0** (`project(blocktime VERSION 0.26.0 …)` in `CMakeLists.txt`).

## Review Focus

1. **A journey leg settled at startup after a crash** (settleIfFlown runs on every block event and at start): the leg
   is linked exactly once; a second settle attempt finds the flight settled and links nothing. Test in Task 7
   (`JourneySettle.LinkWrittenOnce`).
2. **A connecting leg flown by a different ship than its chain's previous leg** (paused at Keflavík, resumed with
   another ship of the layout): its load is the previous leg's flight's passengers and cargo, whatever ship flew it.
   Test in Task 5 (`JourneyStore.ConnectingLoadFromPreviousFlightAnyShip`).
3. **A journey started mid-loop** (ship at leg 4's origin of 6): legs 4, 5, 6, then 1, 2, 3; complete after leg 3,
   releasing the ship where it began. Test in Task 4 (`JourneyStore.StartMidLoopWraps`) and Task 7
   (`JourneySettle.LastLegReleasesShip`).
4. **Delete while a leg is planned**: refused with "Cancel the planned flight XLY 1205 first.", never a raw foreign key
   error. Test in Task 4 (`JourneyStore.DeleteRefusedWhileLegPlanned`).
5. **A free flight number equal to a journey leg's**, typed in New Flight or set at Add Aircraft / on the aircraft
   screen: refused with "1205 is a journey leg's flight number (Around the World)." Test in Task 4
   (`JourneyStore.FreeFlightCantUseLegNumber`).

---

### Task 1: The aircraft files: range and GSX fallbacks

**Files:**
- Modify: `src/catalog.h`, `src/catalog.cpp`, `data/aircraft/*.yaml` (all six), `tests/catalog_test.cpp`,
  `tests/test_airline.h` (the test catalog's YAML, if it builds its own)

**Interfaces:**
- Produces: in `CatalogType`: `int maxRangeNm`; `GroundMinutes groundMin` with
  `struct GroundMinutes { int catering, refuelling, boarding, deboarding; };` (in `catalog.h`).

- [ ] **Step 1: Write the failing tests** in `catalog_test.cpp`:
  - `Catalog.ReadsRangeAndGroundMinutes`: a file with `max_range_nm: 2900` and
    `ground_min: { catering: 5, refuelling: 5, boarding: 10, deboarding: 8 }` gives those values.
  - `Catalog.RangeAndGroundMinutesRequired`: a file missing either fails with `"<file> line N: ..."` naming the key; a
    value ≤ 0 fails.
  - `Catalog.ShippedRangesAndGroundMinutes`: `loadCatalogDir(data/aircraft)` gives the Global Constraints' ranges and
    minutes for all six types (`B738`, `B38F`…: use the codes the files declare).
- [ ] **Step 2: Run** `ctest --preset x64-debug -R Catalog` → the three fail.
- [ ] **Step 3: Implement** the two keys in `parseAircraftFile` (required, > 0) and add them to every aircraft file,
  under `turnaround_min`.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "Aircraft files: range fully loaded and GSX fallback minutes (D-307, D-308)".

### Task 2: Journey rules and flight numbers (pure)

**Files:**
- Create: `src/journey_rules.h`, `src/journey_rules.cpp`, `tests/journey_rules_test.cpp`
- Modify: `src/geo.h`, `src/geo.cpp`, `tests/geo_test.cpp`, `CMakeLists.txt`

**Interfaces:**
- Produces:
  - `double initialCourseDeg(double lat1, double lon1, double lat2, double lon2)` in `geo.h`: true, in [0, 360).
  - In `journey_rules.h`:
    ```cpp
    inline constexpr int kJourneyMinLegs = 4;
    inline constexpr double kJourneyMinNm = 2000;
    struct PlannedLeg { std::string originIcao, destinationIcao; double originLat, originLon, destLat, destLon;
                        bool connecting = false; };
    struct JourneyCheck { int legs = 0; double totalNm = 0; bool enoughLegs = false, farEnough = false,
                          closesLoop = false, firstNotConnecting = true; bool ok() const; };
    JourneyCheck checkJourney(std::string_view startIcao, const std::vector<PlannedLeg>& legs);
    using SkippedDigits = std::bitset<10>;
    // Numbers for legs[from..]: legs[from] gets the lowest valid number > `after` (or >= `first` when from == 0).
    std::optional<std::vector<int>> assignFlightNumbers(int first, SkippedDigits skip,
        const std::vector<double>& coursesDeg, std::size_t from, int after, std::string* error);
    bool oddCourse(double courseDeg);  // 0 <= course < 180
    ```
  - Leg distances use `distanceMeters` / 1852; `closesLoop` is the last leg's destination == `startIcao` and each
    leg's origin == the previous destination (leg 1's == `startIcao`).

- [ ] **Step 1: Write the failing tests:**
  - `Geo.InitialCourse`: KBOS→EIDW ≈ 52° (±1), EIDW→KBOS ≈ 285° (±1), due north 0, due south 180.
  - `JourneyRules.DavesNumberingExample`: first 1200, skip {3, 9}, courses {90,90,90,90,90,90,225,90,90}, from 0 →
    `{1201, 1205, 1207, 1211, 1215, 1217, 1218, 1221, 1225}`.
  - `JourneyRules.CourseParity`: `oddCourse(0)`, `oddCourse(179.9)` true; `oddCourse(180)`, `oddCourse(359.9)` false.
  - `JourneyRules.RenumberFrom`: from 4, after 1211, courses as above → `{1215, 1217, 1218, 1221, 1225}` (the
    returned vector covers legs[from..] only).
  - `JourneyRules.PastNineThousandNineHundredNinetyNine`: first 9995, five eastbound legs → nullopt, error
    `"Leg 3's flight number would pass 9999."`.
  - `JourneyRules.EveryOddDigitSkipped`: skip {1,3,5,7,9} with an eastbound leg → nullopt, error
    `"Every odd last digit is skipped, and leg 1 needs one."`.
  - `JourneyRules.FirstBelowHundred`: first 99 → nullopt, `"The starting flight number must be 100 to 9999."`.
  - `JourneyRules.CheckJourney`: KSAN–KSLC–KABQ–KSLC–KSAN (≈1,850 nm) → `enoughLegs`, `closesLoop`, not `farEnough`;
    the six-leg KBOS–CYYR–BIKF–EIDW–BIKF–CYYR–KBOS → `ok()`; drop the last leg → not `closesLoop`; three legs → not
    `enoughLegs`; leg 1 connecting → not `firstNotConnecting`.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R "Geo|JourneyRules"` → fail (not built).
- [ ] **Step 3: Implement** both files and add them to `blocktime-core` and `blocktime-tests` in `CMakeLists.txt`.
- [ ] **Step 4: Run** → pass.
- [ ] **Step 5: Commit** "Journey rules and generated flight numbers (D-307)".

### Task 3: Migration 19 — the journey tables

**Files:**
- Modify: `src/airline_db.h` (`kAirlineSchemaVersion = 19`), `src/airline_db.cpp` (`kMigration19`, `kMigrations`),
  `tests/airline_db_test.cpp`, `docs/database.md`

**Interfaces:**
- Produces (schema; not a rebuild, existing tables untouched):
  ```sql
  CREATE TABLE journey (
    journey_id INTEGER PRIMARY KEY,
    name TEXT NOT NULL UNIQUE CHECK (length(trim(name)) > 0),
    layout_id INTEGER NOT NULL REFERENCES layout ON DELETE RESTRICT,
    start_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
    airplane_id INTEGER UNIQUE REFERENCES airplane ON DELETE RESTRICT,  -- the ship on it now; NULL = none
    first_flight_number INTEGER NOT NULL CHECK (first_flight_number BETWEEN 100 AND 9999),
    created_at TEXT NOT NULL) STRICT;
  CREATE TABLE journey_skipped_digit (
    journey_id INTEGER NOT NULL REFERENCES journey ON DELETE CASCADE,
    digit INTEGER NOT NULL CHECK (digit BETWEEN 0 AND 9),
    PRIMARY KEY (journey_id, digit)) STRICT;
  CREATE TABLE journey_leg (
    journey_leg_id INTEGER PRIMARY KEY,
    journey_id INTEGER NOT NULL REFERENCES journey ON DELETE CASCADE,
    seq INTEGER NOT NULL CHECK (seq >= 1),
    destination_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
    connecting INTEGER NOT NULL CHECK (connecting IN (0, 1) AND NOT (seq = 1 AND connecting = 1)),
    flight_number TEXT NOT NULL UNIQUE
      CHECK (length(flight_number) BETWEEN 3 AND 4 AND flight_number NOT GLOB '*[^0-9]*'
             AND substr(flight_number, 1, 1) <> '0'),
    UNIQUE (journey_id, seq)) STRICT;
  CREATE TABLE journey_leg_flight (
    journey_leg_id INTEGER PRIMARY KEY REFERENCES journey_leg ON DELETE CASCADE,
    flight_id INTEGER NOT NULL UNIQUE REFERENCES flight ON DELETE RESTRICT) STRICT;
  CREATE TABLE planned_flight_journey_leg (
    planned_flight_id INTEGER PRIMARY KEY REFERENCES planned_flight ON DELETE CASCADE,
    journey_leg_id INTEGER NOT NULL UNIQUE REFERENCES journey_leg ON DELETE RESTRICT) STRICT;
  CREATE INDEX journey_layout ON journey (layout_id);
  CREATE INDEX journey_start_airport ON journey (start_airport_id);
  CREATE INDEX journey_leg_destination ON journey_leg (destination_airport_id);
  ```
  (`journey_leg.journey_id` is covered by the `UNIQUE (journey_id, seq)` index; the PK/UNIQUE columns are their own
  indexes.) A leg's origin isn't stored.

- [ ] **Step 1: Write the failing tests** in `airline_db_test.cpp`:
  - `AirlineDb.Migration19CreatesJourneyTables`: an empty database migrated to 19 has the five tables, `STRICT`, and
    `PRAGMA foreign_key_check` is empty; `user_version` is 19.
  - `AirlineDb.JourneyLegRules`: inserting leg 1 with `connecting = 1`, a flight number `"099"`, `"12A"` or `"12345"`,
    or a second leg with the same number fails; the same seq twice in a journey fails.
  - `AirlineDb.FlownLegKeepsItsFlight`: deleting a journey with a linked leg deletes the link but not the `flight`;
    deleting the `flight` while linked fails (RESTRICT).
  - `AirlineDb.PlannedLegBlocksDelete`: deleting a journey whose leg has a `planned_flight_journey_leg` row fails.
  - The existing "every migration from empty" and Dave's-airline-copy tests run through 19.
  - `AirlineDb.JourneyQueriesUseIndexes`: `EXPLAIN QUERY PLAN` for "legs of a journey by seq" and "the leg of a flight"
    uses an index, no `SCAN`.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R AirlineDb` → fail.
- [ ] **Step 3: Implement** `kMigration19` and bump the version. `docs/database.md`: a "Milestone 19a's tables
  (schema version 19)" section with each table's columns and rules as above, and the entity diagram updated.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "Migration 19: journeys, their legs and the links to flights (D-307)".

### Task 4: The journey store: create, read, start, pause, resume, delete

**Files:**
- Create: `src/journey_store.h`, `src/journey_store.cpp`, `tests/journey_store_test.cpp`
- Modify: `src/planned_flight.cpp` (free-flight number guard), `src/leasing.cpp` and `src/aircraft_model.cpp` (free
  number guard, refusing to return a ship on a journey), `src/airline_session.*`, `CMakeLists.txt`,
  `tests/test_airline.h` (a seeded journey helper)

**Interfaces:**
- Consumes: Task 2's `checkJourney`, `assignFlightNumbers`, `initialCourseDeg`; Task 3's tables.
- Produces (`journey_store.h`):
  ```cpp
  enum class JourneyState { Planned, Flying, Paused, Complete };
  struct NewJourney { std::string name, layoutName, startIcao; int firstFlightNumber = 0; SkippedDigits skip;
                      struct Leg { std::string destinationIcao; bool connecting = false; }; std::vector<Leg> legs;
                      std::string createdAt; };
  struct JourneyLegView { std::int64_t id = 0; int seq = 0; std::string originIcao, destinationIcao, originName,
                          destinationName; double distanceNm = 0, courseDeg = 0; bool connecting = false;
                          std::string flightNumber; std::optional<std::int64_t> flightId; bool planned = false; };
  struct JourneyView { std::int64_t id = 0; std::string name, layoutName, typeCode, family, startIcao, startName;
                       std::optional<std::int64_t> airplaneId; int firstFlightNumber = 0; SkippedDigits skip;
                       std::vector<JourneyLegView> legs; JourneyState state = JourneyState::Planned;
                       std::optional<std::size_t> nextLeg;  // index into legs
                       double totalNm() const; int legsFlown() const; };
  std::optional<std::int64_t> createJourney(db::Database&, const NewJourney&, std::string* error);
  std::vector<JourneyView> listJourneys(db::Database&);  // flying, paused, planned, complete; then by name
  std::optional<JourneyView> loadJourney(db::Database&, std::int64_t journeyId);
  std::optional<JourneyView> journeyOfAirplane(db::Database&, std::int64_t airplaneId);
  // Ships of the journey's layout, in the fleet, inactive, with no planned flight, parked where the journey can
  // start (any non-connecting leg's origin) or resume (the next leg's origin).
  std::vector<std::int64_t> shipsThatCanFly(db::Database&, const JourneyView&);
  bool startJourney(db::Database&, std::int64_t journeyId, std::int64_t airplaneId, std::string* error);
  bool pauseJourney(db::Database&, std::int64_t journeyId, std::string* error);
  bool resumeJourney(db::Database&, std::int64_t journeyId, std::int64_t airplaneId, std::string* error);
  bool deleteJourney(db::Database&, std::int64_t journeyId, std::string* error);
  // "" when free; else why: "1205 is a journey leg's flight number (Around the World)."
  std::string journeyNumberClash(db::Database&, std::string_view flightNumber);
  ```
- State and next leg are derived (`docs/journeys.md`, Lifecycle): Complete = every leg linked; Flying = a ship;
  Paused = no ship, a leg flown; Planned = no ship, none flown. `nextLeg`: none flown and a ship on it → the first
  non-connecting leg (by seq) whose origin is the ship's location; otherwise the first unlinked leg after the
  most recently flown one (latest `block_in_at`), wrapping past the last seq.
- `createJourney` validates `checkJourney` and the numbers (`assignFlightNumbers` from 0 with each leg's course),
  refuses a name in use ("There's already a journey called Around the World."), a number in use by another journey
  leg or a ship's free-flight number (the message names the leg), and writes all rows in one transaction.
- "Inactive" here: in the fleet, delivered, not on a journey, no planned flight.

- [ ] **Step 1: Write the failing tests** in `journey_store_test.cpp` (a seeded airline with airports KBOS, CYYR,
  BIKF, EIDW, KSAN, KSLC, KABQ and two 737-800 Premium ships at KBOS and BIKF):
  - `JourneyStore.CreateAndRead`: the six-leg North Atlantic (legs 2, 3, 5, 6 connecting), first 1200, skip {3, 9} →
    `loadJourney` has 6 legs, origins chained from KBOS, numbers in leg order, state Planned, no next leg, total
    within 1 nm of `checkJourney`'s.
  - `JourneyStore.CreateRefusals`: three legs; a loop under 2,000 nm; not closed; a duplicate name; a number clash with
    another journey; a number equal to a ship's free-flight number: each refused with its message, nothing written.
  - `JourneyStore.StartAtStart`: start with the KBOS ship → Flying, next leg = leg 1, the ship's
    `journeyOfAirplane` is this journey.
  - `JourneyStore.StartMidLoopWraps`: on KSAN–KSLC–KABQ–KSLC–KBOS–KSAN (no connecting legs), a ship parked at KABQ
    starts it → next leg is leg 3 (KABQ–KSLC); after legs 3, 4 and 5 are linked to seeded flights (direct inserts
    into `journey_leg_flight`), next wraps to leg 1.
  - `JourneyStore.StartRefusals`: a ship of another layout; a ship not at a non-connecting leg's origin (at CYYR,
    a connecting leg's origin: "A journey is joined at the start of a connecting chain: KBOS."); a ship with a
    planned flight; a ship on another journey; a journey already flying.
  - `JourneyStore.PauseAndResume`: pause → Paused, ship released; resume with the other ship parked at the next leg's
    origin → Flying; resume with a ship elsewhere → refused "Ship 2 is at KBOS; the journey goes on from BIKF.".
  - `JourneyStore.PauseRefusedWhileLegPlanned`.
  - `JourneyStore.DeleteKeepsFlightsAndShip`: a journey with a flown leg deletes; the `flight` row stays; the ship
    stays where it is and is no longer on a journey.
  - `JourneyStore.DeleteRefusedWhileLegPlanned`: message `"Cancel the planned flight XLY 1205 first."`.
  - `JourneyStore.FreeFlightCantUseLegNumber`: `createPlannedFlight` for a free flight numbered 1205 fails with
    `journeyNumberClash`'s text; leasing with free-flight number 1205 and setting it on the aircraft screen fail the
    same way.
  - `JourneyStore.CantReturnShipOnJourney`: `returnAirplane` refuses "Ship 1 is on the journey Around the World:
    pause it first.".
  - `JourneyStore.ListOrder`: flying, paused, planned, complete.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R JourneyStore` → fail.
- [ ] **Step 3: Implement** `journey_store.*`; call `journeyNumberClash` from `createPlannedFlight` (free flights only),
  `leaseAirplane` and the aircraft screen's flight-number save; the journey check in `returnAirplane`. Add
  `AirlineSession::journeys()` returning `listJourneys`.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "Journeys: create, start mid-loop, pause, resume, delete (D-307, D-308)".

### Task 5: Planning a journey leg: Continue Journey

**Files:**
- Modify: `src/planned_flight.*` (`NewPlannedFlight`, `PlannedFlightView`, `createPlannedFlight`,
  `currentPlannedFlight`), `src/flight_draft.*`, `src/journey_store.*`, `src/dispatch_model.*`, `src/fleet_model.*`,
  `src/app_main.cpp` (FleetState), `qml/FleetPage.qml`, `qml/FleetCard.qml`
- Test: `tests/journey_store_test.cpp`, `tests/flight_draft_test.cpp`, `tests/planned_flight_test.cpp`,
  `tests/qt_models_test.cpp`

**Interfaces:**
- Consumes: Task 4's `JourneyView`, `journeyOfAirplane`, `fullLoads` (loads.h).
- Produces:
  - `struct JourneyLegPlan { std::int64_t journeyLegId = 0; std::string journeyName, destinationIcao,
    flightNumber; FlightKind kind; LoadRoll loads; bool connecting = false; int legNumber = 0, legCount = 0; };`
  - `std::optional<JourneyLegPlan> nextLegPlan(db::Database&, const FlightAirplane&, std::string* error)` in
    `journey_store.h`: the kind by role (airliner → passenger, executive → vip, freighter → cargo); loads =
    `fullLoads(...)` for a leg that isn't connecting; for a connecting leg, the previous leg's (by seq, wrapping)
    linked flight's `flight_cabin` passengers and `cargo_lb`. Refuses when the ship isn't on a journey, the next
    leg's origin isn't where the ship is, or a connecting leg's previous leg isn't flown.
  - `static FlightDraft FlightDraft::forJourneyLeg(FlightAirplane, Rates, const JourneyLegPlan&, const
    DestinationCheck&)`: kind, loads, destination and number fixed; `journeyLeg()` returns the plan;
    `setKind`, `setBellyCargo`, `setFullyLoaded`, `setDestination` and `setFlightNumber` do nothing on it.
  - `NewPlannedFlight::journeyLegId` (`std::optional<std::int64_t>`); `PlannedFlightView::journeyLegId` and
    `journeyName`, `legNumber`, `legCount`.
  - `createPlannedFlight`: writes `planned_flight_journey_leg` with the flight; refuses a free flight for a ship on a
    journey ("Ship 1 is on the journey Around the World: use Continue Journey.") and a leg that isn't the ship's
    journey's next leg.
  - `DispatchModel::openForJourneyLeg(int airplaneId) -> bool` (Q_INVOKABLE); the form shows the leg as fixed, with
    a line "Around the World · leg 14 of 32 · full load" (or "· load carried from KBOS" for a connecting leg).
  - Fleet card for a ship on a journey: `group` "journey", main button "Continue Journey" (or "Continue Flight"
    while its leg is planned, as today), `leg` text "Around the World · next RCTP → RJTT". A paused or planned
    journey changes nothing on the card. `FleetState` gains `std::map<std::int64_t, QString> journeyByAirplane`.

- [ ] **Step 1: Write the failing tests:**
  - `JourneyStore.NextLegPlanFullLoad`: the KBOS ship on North Atlantic, a 737-800 Premium (12 first, 148 economy) →
    passenger, cabins 12 / 148, cargo = `fullLoads(...).cargoLb`, number 1201 (with the seeded numbering), leg 1 of 6.
  - `JourneyStore.ConnectingLoadFromPreviousFlightAnyShip`: leg 1 settled by Ship 1 with 160 passengers and 7,000 lb
    cargo; paused; resumed at CYYR with Ship 2 → leg 2's plan carries 12 / 148 and 7,000 lb.
  - `JourneyStore.NextLegPlanRefusals`: a ship on no journey; a ship moved away from the next leg's origin.
  - `FlightDraft.JourneyLegIsFixed`: after `setKind(Charter)`, `setFullyLoaded(false)`, `setFlightNumber("9")`,
    `setDestination(other)`, the draft's kind, loads, number and destination are unchanged; `toNew()` carries
    `journeyLegId`.
  - `PlannedFlight.JourneyLegLinkWritten`: `createPlannedFlight` with `journeyLegId` writes the link;
    `currentPlannedFlight()` returns `journeyLegId`, `journeyName`, `legNumber`, `legCount`; Cancel flight removes the
    link (CASCADE).
  - `PlannedFlight.FreeFlightRefusedOnJourney` and `PlannedFlight.WrongLegRefused` with their messages.
  - `FleetModel.JourneyCard`: a ship on a journey has `group == "journey"`, `button == "Continue Journey"`, the `leg`
    line; `DispatchModel.OpensJourneyLeg`: `openForJourneyLeg(1)` is true and the form's leg line is as above.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R "JourneyStore|FlightDraft|PlannedFlight|FleetModel|DispatchModel"`
  → the new ones fail.
- [ ] **Step 3: Implement** the core, then the models; FleetPage's main-button handler calls
  `openForJourneyLeg` when the card's group is "journey" and no flight is planned.
- [ ] **Step 4: Run** `ctest --preset x64-debug` and qmllint → pass / only ReplayBar's line. By eye: in the debug
  build, create a journey through a scratch test hook or the demo database (see Task 9), start it, and check the Fleet
  card and the form with `--demo --grab --page 2`.
- [ ] **Step 5: Commit** "Continue Journey: a journey leg at full or carried load (D-307)".

### Task 6: SimBrief's passenger cuts on journey legs

**Files:**
- Modify: `src/simbrief.h`, `src/simbrief.cpp`, `src/planned_flight.*`, `src/dispatch_model.cpp`,
  `src/dispatch_report.*`
- Test: `tests/simbrief_test.cpp`, `tests/qt_models_test.cpp` (the `Dispatch.*` import tests)

**Interfaces:**
- Produces:
  - `struct ExpectedLoad` gains `bool journeyLeg = false`; `loadMismatch` doesn't refuse **fewer** passengers when
    `journeyLeg` (more is still refused, as is a different flight number).
  - `std::vector<CabinLoad> trimPassengers(std::vector<CabinLoad> cabins, int keep)`: removes passengers from
    economy first, then business, then first (D-309, Claude's call) until `keep` remain.
  - `bool setPlannedCabins(db::Database&, std::int64_t plannedFlightId, const std::vector<CabinLoad>&, std::string*)`,
    in the caller's transaction like `setPlannedCargo`.
  - The dispatch report's offload line names the passengers too: "SimBrief offloaded 12 passengers and 1,200 lb of
    cargo for its weight limits; this flight now carries 148 passengers and 5,800 lb."
  - After Accept a passenger cut is refused like a cargo cut ("SimBrief has 148 passengers; this flight was accepted
    with 160. …").

- [ ] **Step 1: Write the failing tests:**
  - `Simbrief.JourneyLegAcceptsFewerPassengers`: plan 148 pax, expected 160 with `journeyLeg` → nullopt; without →
    the existing refusal; plan 170 with `journeyLeg` → refused.
  - `Simbrief.TrimPassengersEconomyFirst`: {first 12, economy 148} keep 150 → {12, 138}; keep 5 → {5, 0}.
  - `Dispatch.JourneyLegTakesSimbriefsPassengers`: import on a journey leg with 148 pax stores cabins 12 / 136, the
    report shows the line above, the preview's fares drop.
  - `Dispatch.JourneyLegPassengerCutAfterAcceptRefused`.
  - `Dispatch.FreeFlightPassengerCutStillRefused` (D-297 unchanged).
- [ ] **Step 2: Run** `ctest --preset x64-debug -R "Simbrief|Dispatch"` → fail.
- [ ] **Step 3: Implement**; the import branch sets `journeyLeg` from `PlannedFlightView::journeyLegId`.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "Journey legs take SimBrief's passenger cuts (D-307)".

### Task 7: Settling a journey leg

**Files:**
- Modify: `src/flight_settlement.cpp`, `src/journey_store.*` (`linkSettledLeg`), `src/settlement_coordinator.cpp`
  (the Live notice, if it lists settle notices)
- Test: `tests/flight_settlement_test.cpp` (or a new `tests/journey_settle_test.cpp` in the same target)

**Interfaces:**
- Consumes: `PlannedFlightView::journeyLegId` (Task 5), `SettledFlight::diverted`.
- Produces: `bool linkSettledLeg(db::Database&, std::int64_t journeyLegId, std::int64_t flightId, bool diverted,
  std::string* error)`, called inside `settleFlight`'s transaction before the planned flight is deleted (its link
  row goes with it by CASCADE). Not diverted: insert `journey_leg_flight`; if every leg is now linked, set
  `journey.airplane_id` NULL (complete, ship released where it parked). Diverted: no link; `journey.airplane_id`
  NULL (paused at that leg's origin, the ship at the diversion airport). `SettledFlight` gains
  `std::string journeyNote`: "Around the World: leg 14 of 32 flown.", "Around the World is complete.", or "Around the
  World is paused: the flight diverted to RJAA. Fly a 737-800 Premium to RCTP to resume.".

- [ ] **Step 1: Write the failing tests** (`JourneySettle.*`), each through `settleFlight` with a fixture flown flight:
  - `LegLinked`: the leg gets its `flight_id`; the journey stays Flying with the next leg after it.
  - `LinkWrittenOnce`: settling the same flown flight again fails as today (D-113) and leaves one link.
  - `LastLegReleasesShip`: the final unflown leg (of a mid-loop start) → Complete, `airplane_id` NULL, the ship at the
    arrival airport, `journeyNote` "… is complete.".
  - `DiversionPauses`: arrival ≠ the leg's destination → no link, Paused, next leg unchanged, the ship at the
    diversion airport, the note as above.
  - `FailureWritesNothing`: a link that can't be written (the leg deleted under it in the test) rolls back the whole
    settle.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R JourneySettle` → fail.
- [ ] **Step 3: Implement**; the app shows `journeyNote` where settle notices go today.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "Settling links a journey leg; a diversion pauses the journey (D-307, D-308)".

### Task 8: Measurements and GSX gap filling

**Files:**
- Create: `src/journey_measure.h`, `src/journey_measure.cpp`, `tests/journey_measure_test.cpp`
- Modify: `CMakeLists.txt`, `src/airline_session.*`

**Interfaces:**
- Consumes: Task 4's `JourneyView`; `flight`, `flight_phase`, `flight_service`, `flight_cabin`; Task 1's
  `GroundMinutes`.
- Produces:
  ```cpp
  struct ServiceMinutes { double minutes = 0; bool estimated = false; };
  struct LegMeasurement {
    std::int64_t journeyLegId = 0, flightId = 0;
    int blockS = 0, taxiOutS = 0, taxiInS = 0, airborneS = 0;   // phases as docs/journeys.md, 0 when missing
    int fuelUsedLb = 0, fuelAddedLb = 0, cargoLb = 0, passengers = 0; double distanceNm = 0;
    ServiceMinutes deboardingBefore;          // the previous leg's in loop order; expected unless this leg is connecting
    ServiceMinutes catering, refuelling, boarding;  // boarding not expected on a connecting leg
  };
  // Raw minutes per leg (summed when a service ran twice); nullopt = missing.
  struct LegServices { std::optional<double> deboardingBefore, catering, refuelling, boarding; int fuelAddedLb = 0;
                       bool connecting = false; };
  std::vector<std::array<ServiceMinutes, 4>> fillServiceGaps(const std::vector<LegServices>&, const GroundMinutes&);
  std::vector<LegMeasurement> measureJourney(db::Database&, const JourneyView&, const GroundMinutes&);  // flown legs
  ```
- Gap rules (`docs/journeys.md`, Measurements): boarding, deboarding, catering → mean of the other legs that have it
  (connecting legs don't count for deboarding/boarding, nor need them); refuelling → mean of (fuel added ÷ minutes)
  over legs with both > 0, × this leg's fuel added; none anywhere → the fallback; a connecting leg's deboarding and
  boarding are "not expected" (minutes 0, not estimated).

- [ ] **Step 1: Write the failing tests:**
  - `JourneyMeasure.NothingMissing`: four legs with all services → no `estimated`, minutes as given, two refuels on a
    leg summed.
  - `JourneyMeasure.CateringFromOtherLegs`: catering missing on leg 2 of 4 (others 2.2, 3.4, 3.8) → 3.13 estimated.
  - `JourneyMeasure.RefuellingAsRate`: legs with 6,000 lb in 3 min and 8,000 lb in 4 min; leg 3 added 10,000 lb with
    no refuel → 5.0 estimated.
  - `JourneyMeasure.FallbackWhenNoLegHasIt`: no catering anywhere → 5 (the 737 fallback) on every leg, estimated.
  - `JourneyMeasure.ConnectingExpectsOnlyCateringAndRefuelling`: a connecting leg without boarding or deboarding has
    them not estimated and 0.
  - `JourneyMeasure.FromTheDatabase`: a journey with two settled legs seeded with phases and services → block, taxi
    out (`taxi_out`→`takeoff`), taxi in (`taxi_in`→`arrived`), airborne (`takeoff`→ first `landing`), fuel used and
    added, distance, the services.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R JourneyMeasure` → fail.
- [ ] **Step 3: Implement**; `AirlineSession::journeyMeasurements(journeyId)` for 19c.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "Journey measurements with GSX gaps filled (D-307)".

### Task 9: The Journeys page in the sidebar, the demo, docs and the release

**Files:**
- Create: `qml/JourneysPage.qml` (empty state only), `src/journey_list_model.h/.cpp` (a minimal model: count and the
  empty text; 19b grows it)
- Modify: `qml/Sidebar.qml`, `qml/Main.qml`, `qml/Theme.qml` (only if a size is needed), `src/app_main.cpp`,
  `CMakeLists.txt` (version 0.26.0, the new files), the demo seed (wherever `--demo` builds its scratch airline: one
  journey flying with two legs flown, one planned), `docs/design.md` (§16's Journeys part points to
  `docs/journeys.md`), `docs/roadmap.md` (milestone 19 split into 19a–19c, 19a done), `docs/journeys.md` ("As built"
  notes if anything moved), `README.md` (only if steps changed), `docs/progress.md`, `docs/decisions.md` (D-309: this
  plan's own calls), `tests/qt_models_test.cpp`

**Interfaces:**
- Produces: a "Journeys" nav item after Fleet; `JourneysPage` showing "No journeys yet. New Journey comes in the next
  version." when empty, or "N journeys" (19b replaces it); `JourneyListModel` with `count` and `emptyText`.

- [ ] **Step 1: Write the failing test** `JourneyListModel.EmptyAndCount`: with no journeys `count == 0` and the empty
  text above; with the demo seed, 2.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R JourneyListModel` → fail.
- [ ] **Step 3: Implement** the model, the page and the nav item; the demo seed.
- [ ] **Step 4: Run** `cmake --build --preset x64-debug`, `ctest --preset x64-debug`, qmllint → pass / ReplayBar only.
  `BlockTime.exe --demo --grab` the Journeys page and Fleet (the journey ship's card) and check them by eye. Then
  `cmake --build --preset x64-release` and `ctest --preset x64-release` → pass.
- [ ] **Step 5: Code review** (`requesting-code-review`, a fresh reviewer on the whole milestone), then
  `receiving-code-review` for its findings; fix the Critical and Important ones, list deferred minors in progress.md.
- [ ] **Step 6: Commit** "0.26.0: milestone 19a, the journeys foundation (D-307, D-308, D-309)" and push `main`
  (D-121).

## Not in 19a (for 19b and 19c)

- 19b: the Journeys list (cards, leg bar, mini map, status), New Journey and Edit legs (`replaceUnflownLegs` and
  renumbering from the last flown leg, in the store with its tests), the range and runway warnings, Delete with its
  confirmation, Start / Pause / Resume buttons.
- 19c: a journey's page (leg list with folded flown legs and connecting chains, a flown leg's mini map and summary from
  `measureJourney`, a leg-to-come's preview), and a journey line on Live's header.
