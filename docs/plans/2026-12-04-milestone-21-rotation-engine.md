# Milestone 21 — The Rotation Engine Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** ships assigned to a complete journey fly it in the background. A dispatcher makes each ship's day at 5:30 AM
local and freezes it. Ships fly their legs with small variation, store each leg's timeline at departure, and settle it
at block in with the usual money plus admin fees. The engine runs on one worker thread with a one-minute timer, catches
up after a gap and pauses while Dave records. Money groups the legs as one line per rotation per day, and a complete
journey's page becomes the rotation's page.

**Architecture:** plain C++ in `blocktime-core`, in four layers:
- `rotation_store` holds the rotation's ships and their actions, against migration 20.
- `rotation_config` reads `rotations.yaml` (the dispatcher's numbers, the variation and the admin fees).
- `rotation_dispatch` is a pure function from a ship's position to its frozen day.
- `rotation_engine` moves every ship to `now` as one ordered stream of events. It rolls, stores and settles legs. The
  same call does live running and catch-up.

The app runs the engine in `RotationWorker` (a QObject on its own QThread with its own database connection). It
reports through queued signals, like the recorder. `blocktime-rotations` is a console tool that runs a scratch copy of
Dave's airline forward a few days. Delays, events, weather, the Flight Board, the live view and taking over are
milestones 22–25.

**Tech Stack:** C++20 (MSVC), SQLite through the sqlite3 C API, yaml-cpp (`config_yaml.h`), `std::chrono` time
zones, GoogleTest, Qt 6 / QML (Basic style).

**Spec:** `docs/rotations.md` (the design and "Milestones" item 1); D-328 to D-337 in `docs/decisions.md`; D-292 and
`docs/money.md` "Rotations, later" for the admin fees; `docs/journeys.md` for the measurements a rotation reuses.

## Findings and Claude's calls (D-338, Proposed)

The design leaves names, tables, the admin fee formula and the distributions to the builder. These calls fill those
gaps. Each one goes in D-338 for Dave to confirm.

- **Version 0.31.0.** The dropped spike's build was 0.30.0 on its own branch. Skipping that number keeps every version
  Dave has run unique.
- **A new config file, `rotations.yaml`**, beside `rates.yaml` and copied by hand the same way (README). `rates.yaml`
  says every key is required, so adding keys there would stop Dave's own copy from reading, and with it his settling.
  Milestone 24 adds the delay rates to the same file. Without the file the engine doesn't run, and the rotation page
  says why (happy path, D-099).
- **The engine is stateless between ticks.** Each tick it reads every rotation ship's state from the database, builds
  the ship objects, moves them to now and writes what happened. A restart, a crash or a catch-up of any length goes
  down the same path.
- **One ordered stream of events.** `advanceTo(now)` repeatedly takes the earliest due event of any ship (ties go to
  the lower ship number) and applies it in its own transaction. The events are dispatch a day, depart a leg and settle
  a leg. Spacing reads the other ships' days, so this order makes catch-up and live running agree exactly. A test
  checks that advancing in steps writes the same rows as one jump.
- **Rolls:** `splitmix64` seeded with FNV-1a 64 of `"<purpose>|<airplaneId>|<journeyLegId>|<scheduledOut>"`, where
  purpose is `load` or `fly`. A roll is `(next() >> 11) * 0x1.0p-53`. No `std::` distributions, whose output differs
  between standard libraries.
- **Inputs are read as of the leg.** Dave's taxi medians are read before the leg's scheduled departure
  (`taxiHistory(..., beforeInstant)`). The admin fees' hours are Dave's hours before the leg's block in. A flight Dave
  flies later can't change a leg that catch-up settles afterwards. `rates.yaml` is read when the leg settles, as for
  his flights.
- **Schedules are on a 5-minute grid.** Each scheduled departure is rounded up to the next 5 minutes, and its scheduled
  arrival is that departure plus the leg's measured block time.
- **A day's first departure** is the later of the day's dispatch time and the moment the ship is ready. After a night
  on the ground the ship is ready at dispatch, so the first leg leaves at 5:30. When the ship was assigned or resumed,
  or blocked in, after 5:30, it's ready at that moment plus the leg's ground time. Deboarding is left out when the ship
  was idle rather than just landed.
- **Spacing, read strictly but without overnights.** A ship's ground interval at an airport runs from its scheduled
  arrival to its scheduled departure. Before the day's first departure the interval is that instant only, since two
  ships often spend the night at one airport. A day's last arrival is held for its next ground time. A candidate
  departure moves later in 5-minute steps until its ground intervals at both ends are 30 minutes clear of every other
  ship of the rotation. A leg that can't then depart before the curfew ends the day.
- **The day's end.** A passenger leg is added while its scheduled departure is before 11 PM local at its origin. A
  connecting leg after a chain's first leg is always added (D-307). A freighter's legs are added while they depart
  before its dispatch plus 24 hours. A day always ends after a non-connecting leg's arrival, so no chain is cut.
- **Dropping legs:** when a departure's actual block out falls in the curfew, it and the day's remaining legs are
  deleted rather than flown. Undeparted scheduled legs are also deleted when a ship is paused or removed and parks.
  A departed leg can never be deleted: `background_leg` points at its scheduled leg with `ON DELETE RESTRICT`.
- **Which leg comes next:** after a background leg, the leg after the last one the ship flew (wrapping at the end),
  when the ship is parked at that leg's destination. Otherwise it's the first non-connecting leg, by seq, whose origin
  is the ship's airport. Assign and Resume are refused when there's none.
- **Every dispatch writes a `ship_day` row, even an empty one** (a ship assigned during the curfew). The next dispatch
  is the first 5:30 AM local at the ship's airport after the latest `ship_day`, or its last block in if that's later.
- **The timeline in milestone 21** rolls a leg in segments:
  - **Taxi out:** Dave's median at the origin (else the journey flight's) + U(−1, +3) min. With a 1 in 10 chance it's
    + U(10, 20) min instead.
  - **Airborne:** the journey flight's × U(0.95, 1.05).
  - **Taxi in:** Dave's median at the destination (else the journey flight's) + U(−2, +3) min, at least 1 min.
  - **The ground time before the next leg:** each service ± U(0, 3) min either way, never below 0.

  Phase starts are mapped segment by segment from the journey flight's phases. Pushback and taxi_out are scaled within
  taxi out, climb to approach within airborne, and taxi_in and arrived within taxi in. All values are rotations.yaml
  keys.
- **Fuel:** block-out fuel is the journey flight's `fuel_out_lb` or the fuel on board, whichever is more. The fuel
  added is the difference. The fuel used is the journey flight's × (airborne / its airborne). The fuel on board
  after is block-out fuel less fuel used.
- **Money:** `pricePreview` with the leg's load, `planBlockS` set to the scheduled block, `actualBlockHours` set to the
  rolled block, `fuelAddedLb`, the ship's lease rate and today's `rates.yaml`. One more cost line follows: ADMIN FEES,
  category `admin_fees`.
- **The admin fees:**
  - Formula: `(per_block_hour × block h + per_nm × nm) × ramp`, with `ramp = 1 − (1 − share_at_ramp_end) ×
    min(hours, ramp_hours) / ramp_hours`.
  - Rates by family (narrowbody, widebody), in rotations.yaml.
  - The test pins the nets, not the constants. The implementer tunes the constants until the reference legs land in
    D-292's windows.
- **Loads:**
  - Rolled at dispatch with `rollLoads`. The day band comes from the scheduled departure's local hour at the origin.
  - Each cabin is capped at the journey flight's passengers, and cargo at its cargo. With belly cargo off, a passenger
    leg carries no cargo.
  - A connecting chain rolls at its first leg and copies that load to each leg, its cargo capped at the chain's
    lowest.
  - BBJ2 rotations are VIP (`journeyKind`).
- **The rotation's page** is the complete journey's page with a Rotation section under the header: Assign ship (a
  choice like Start's), a Belly cargo toggle (passenger layouts only), a row per ship ("Ship 3 · Active · at KOAK",
  with Pause/Resume and Remove), and the background legs by day ("Thu 4 Dec · 7 legs · 6 on time · +$2,940"),
  newest first, each opening to its legs. A short notice replaces the section when `rotations.yaml` doesn't read.
- **Fleet:** a rotation ship's card has the rotation border and ribbon (`group: "rotation"`, the rotation's name). An
  active one has no fly button and reads "Flying West Coast Hops - Reverse". A paused one flies free flights as usual.
- **Refusals:**
  - A rotation ship can't be planned unless it's paused.
  - It can't start or resume a journey, and can't be returned.
  - A journey can't be deleted while it has rotation ships or background legs.
- **The developer tool** `blocktime-rotations` works on a scratch copy only (D-226). Dave's airline is never written.
- **Pause while recording** is read from the event log, not from signals. The engine waits while the newest flight
  file's last line isn't `flight_finished` (`recordingOpen`). This holds across restarts too, since `EventLog` reopens
  that file.

## Global Constraints

- A rotation is a complete journey with ships assigned, **at most legs − 1** ships. Its ships: the journey's layout,
  in the fleet, delivered, on no journey, no planned flight, parked at the origin of one of its non-connecting legs
  (D-328, D-329).
- Ship states: **Active**, **Paused** (it finishes its current leg first; Dave's for free flights), **Remove** (after
  its current leg; Inactive where it parks). A paused ship resumes from an origin of one of its non-connecting legs.
- Dispatch at **5:30 AM local** where the ship is. The first passenger departure is no earlier. Curfew: no passenger
  departure **11 PM–5:30 AM** local at the origin, except a chain's later legs. Freighters: 24 hours from dispatch
  (D-337).
- Each leg: the journey flight's **block time**. Ground time is deboarding + the longer of catering and refuelling +
  boarding, or at a connecting stop only the longer of the two (`journeys.md`'s fills), plus **20 min slack**. No crew
  rest.
- **Spacing 30 min** within a rotation, applied only when a day is made (D-337).
- Schedules are frozen. A flight **never departs before its scheduled time**. On time means **within 15 min** of the
  scheduled arrival.
- **Paused from `flight_accepted` to `flight_finished`.** Catch-up runs after, and each leg's money is dated at its
  block in (D-330).
- **History is facts.** A departed leg's timeline and a settled leg's money are written once, never updated or deleted
  (D-331). Background legs aren't in `flight`: they never count toward Dave's hours, slots or logbook (D-114).
- **Same results whether the app was open or not** (rotations.md anti-goal).
- Database rules: CLAUDE.md (D-078, D-090). STRICT tables, FKs with explicit `ON DELETE`, indexes on FKs, money in
  cents and multiples of $5, instants as `YYYY-MM-DDTHH:MM:SSZ`.
- The engine never touches Qt objects. The worker reports by queued signals (D-330).
- QML only displays. Every text comes from C++ with a test. Every QML file has the GPL header, `import BlockTime`,
  `pragma ComponentBehavior: Bound` and `required` properties. Every colour and size is in `Theme.qml`. No continuous
  animation. Design for 1920×1080 (D-248).
- No warnings at `/W4 /permissive- /utf-8`. `x64-debug` and `x64-release` build and pass `ctest`. qmllint reports only
  ReplayBar's old info line. Dave runs the release build.
- `--demo`, `--grab` and `blocktime-rotations` only touch a scratch copy (D-226).
- Version **0.31.0**. Migration **20**.

## Review Focus

1. **Catch-up across a recording.** Dave records a 6-hour flight while ships are mid-day. When it ends, the legs that
   fell inside it are flown and dated as they happened, exactly as without the pause. Test in Task 5
   (`RotationEngine.PausedSpanCatchesUpIdentically`).
2. **Two ships of one rotation spending the night at one airport.** Both must get a day. The second is held only as
   long as spacing needs (here until its first turn clears the first ship's), not pushed to the curfew. Test in Task 3 (`RotationDispatch.TwoShipsSameAirport`).
3. **A time-zone and DST edge.** A ship's day starts in Phoenix (no DST) and its legs depart from Los Angeles. On
   the night DST ends, the curfew and 5:30 are read in each airport's own zone. Tests in Task 3
   (`RotationDispatch.CurfewInOriginZone`) and Task 1 (`Dates.NextLocalTimeAcrossDstEnd`).
4. **Removing or pausing a ship mid-leg.** Its flying leg still settles and its money posts. Only undeparted legs go,
   and Remove frees the ship at its arrival airport. Test in Task 5 (`RotationEngine.RemoveAfterCurrentLeg`).
5. **Settling twice after a crash.** If the app dies between a leg's money and its settlement row, the leg must never
   post twice (one transaction). Test in Task 5 (`RotationEngine.SettleIsOneTransaction`, which fails a write midway
   and re-runs).

---

### Task 1: Migration 20 and the rotation store

**Files:**
- Create: `src/rotation_store.h`, `src/rotation_store.cpp`, `tests/rotation_store_test.cpp`,
  `tests/rotation_fixture.h`
- Modify: `src/airline_db.cpp` (`kMigration20`, `kMigrations`), `src/dates.h`, `src/dates.cpp`,
  `src/journey_store.cpp` (`shipsThatCanFly`, `startJourney`, `resumeJourney`, `deleteJourney`),
  `src/planned_flight.cpp` (refuse an active rotation ship), `src/leasing.cpp` (`returnAirplane`),
  `tests/airline_db_test.cpp`, `tests/dates_test.cpp`, `CMakeLists.txt`, `docs/database.md`

**Interfaces:**
- Produces, migration 20 (each table STRICT, each FK indexed):
  - `ALTER TABLE journey ADD COLUMN belly_cargo INTEGER NOT NULL DEFAULT 1 CHECK (belly_cargo IN (0, 1))`.
  - `rotation_ship`: `airplane_id` PK (FK airplane RESTRICT), `journey_id` (FK journey RESTRICT),
    `paused` 0/1, `removing` 0/1, `CHECK (NOT (paused AND removing))`, and `active_since` (instant: assigned or last
    resumed).
  - `ship_day`: `ship_day_id` PK, `airplane_id` (FK RESTRICT), `journey_id` (FK RESTRICT), `dispatched_at`, and
    `UNIQUE (airplane_id, dispatched_at)`.
  - `scheduled_leg`:
    - `scheduled_leg_id` PK, `ship_day_id` (FK CASCADE), `journey_leg_id` (FK RESTRICT) and `day_seq` ≥ 1.
    - `scheduled_out_at` and `scheduled_in_at`, with `CHECK (in > out)`.
    - `cargo_lb` ≥ 0, and `UNIQUE (ship_day_id, day_seq)`.
  - `scheduled_leg_cabin`: PK `(scheduled_leg_id, cabin_class)`, FK CASCADE, `passengers` ≥ 0.
  - `background_leg` (written once at departure):
    - `scheduled_leg_id` PK (FK scheduled_leg **RESTRICT**).
    - `block_out_at`, `takeoff_at`, `landing_at` and `block_in_at`, strictly increasing (CHECKs).
    - `fuel_on_record_lb`, `fuel_out_lb` and `fuel_in_lb`, each ≥ 0.
  - `background_leg_phase`: PK `(scheduled_leg_id, phase)`, FK background_leg CASCADE, `starts_at`.
  - `background_leg_settlement`: `scheduled_leg_id` PK (FK background_leg RESTRICT), `settled_at`.
  - `background_leg_money_line`: `ledger_line_id` PK (FK ledger_line RESTRICT), `scheduled_leg_id` (FK
    background_leg_settlement RESTRICT, indexed).
  - `INSERT INTO ledger_category VALUES ('admin_fees', 'Admin fees')`.
- Produces, `dates.h`:
  ```cpp
  // The first instant strictly after `after` when the local clock in `ianaZone` reads hh:mm; nullopt for an unknown
  // zone. A wall time skipped by DST resolves to the instant after the gap.
  std::optional<std::chrono::sys_seconds> nextLocalTime(std::string_view ianaZone, std::chrono::sys_seconds after,
                                                        int hour, int minute);
  // Local minutes since midnight (0–1439) in the zone at `at`; nullopt for an unknown zone.
  std::optional<int> localMinuteOfDay(std::string_view ianaZone, std::chrono::sys_seconds at);
  std::string formatInstant(std::chrono::sys_seconds at);           // "2026-12-04T12:30:00Z"
  std::optional<std::chrono::sys_seconds> parseInstant(std::string_view text);
  ```
- Produces, `rotation_store.h`:
  ```cpp
  enum class RotationShipState { Active, Paused, Removing };
  struct RotationShip { std::int64_t airplaneId = 0; std::string label, airportIcao; RotationShipState state; };
  struct RotationView {
      std::int64_t journeyId = 0;
      std::string name;
      bool bellyCargo = true, offersBellyCargo = false;  // offered for passenger (airliner) layouts only
      int maxShips = 0;                                   // legs − 1
      std::vector<RotationShip> ships;                    // by ship number
  };
  std::optional<RotationView> loadRotation(db::Database& db, std::int64_t journeyId);  // complete journeys only
  std::optional<std::int64_t> rotationOfAirplane(db::Database& db, std::int64_t airplaneId);  // its journey
  std::vector<std::int64_t> shipsThatCanJoin(db::Database& db, std::int64_t journeyId);       // by id
  bool assignShip(db::Database& db, std::int64_t journeyId, std::int64_t airplaneId, std::string_view now,
                  std::string* error);
  bool pauseShip(db::Database& db, std::int64_t airplaneId, std::string* error);
  bool resumeShip(db::Database& db, std::int64_t airplaneId, std::string_view now, std::string* error);
  bool removeShip(db::Database& db, std::int64_t airplaneId, std::string* error);  // sets removing; the engine frees it
  bool setBellyCargo(db::Database& db, std::int64_t journeyId, bool on, std::string* error);
  // "" when it may; else "Ship 3 flies West Coast Hops - Reverse: pause it on the rotation's page to fly it yourself."
  std::string rotationFlyRefusal(db::Database& db, std::int64_t airplaneId);
  ```
- `tests/rotation_fixture.h`: `RotationFixture` builds on journey_store_test's helpers. It holds:
  - airports KSLC (America/Denver), KPHX (America/Phoenix), KOAK and KPDX (America/Los_Angeles);
  - a 737-800 Economy layout with a profile;
  - "West Coast Hops" KSLC–KPHX–KOAK–KPDX–KSLC, complete, each leg flown in 1:45 block with phases (pushback,
    taxi_out, takeoff, climb, cruise, descent, approach, landing, taxi_in, arrived; taxi out 6 min, airborne 95 min,
    taxi in 4 min), services (deboarding 15,
    catering 20, refuelling 15, boarding 25 min), 150 economy passengers, 2,000 lb cargo, fuel out 18,000 lb and
    fuel used 9,000 lb;
  - ships 1–3 of that layout parked at KSLC.

- [ ] **Step 1: Write the failing tests**
  - `Dates.NextLocalTime`: from `2026-12-04T00:00:00Z`, 5:30 in America/Denver is `2026-12-04T12:30:00Z`. From that
    instant itself, it's the next day's.
  - `Dates.NextLocalTimeAcrossDstEnd`: 5:30 in America/Los_Angeles after `2026-11-01T06:00:00Z` is
    `2026-11-01T13:30:00Z` (PST).
  - `Dates.LocalMinuteOfDay`: `2026-12-05T07:00:00Z` in America/Los_Angeles is 1380 (11 PM).
  - `AirlineDb.Migration20`: an empty database reaches version 20 with `foreign_key_check` empty. `admin_fees` is in
    `ledger_category`. Deleting a `scheduled_leg` with a `background_leg` fails (RESTRICT).
  - `RotationStore.AssignUpToLegsMinusOne`: ships 1–3 are assigned. A fourth ship (added at KSLC) is refused with
    "West Coast Hops has 3 ships, its most (one fewer than its legs)."
  - `RotationStore.AssignRefusals`:
    - an incomplete journey → "Fly every leg of Mountain Loop before it can be a rotation.";
    - a ship at KDEN → "Ship 4 is at KDEN: assign a ship parked where one of West Coast Hops' legs starts.";
    - a ship on a journey, and a ship with a planned flight, are refused too.
  - `RotationStore.PauseResumeRemove`: the states move Active → Paused → Active. `removeShip` gives Removing.
    `resumeShip` at KDEN is refused.
  - `RotationStore.RotationShipRefusals`:
    - `rotationFlyRefusal` gives the text above for an active ship, and "" for a paused one;
    - `createPlannedFlight` with an active ship fails with that text;
    - `startJourney` and `returnAirplane` are refused;
    - `deleteJourney` on the rotation gives "West Coast Hops has ships on its rotation: remove them first.";
    - `shipsThatCanFly` leaves rotation ships out.
  - `RotationStore.BellyCargoOffered`: on for the airliner layout by default. `setBellyCargo(false)` reads back. A
    freighter journey's `offersBellyCargo` is false.

- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R "Dates|AirlineDb|RotationStore"`
  Expected: build errors (`rotation_store.h` missing, `nextLocalTime` undeclared).

- [ ] **Step 3: Implement** migration 20, the `dates.h` functions (`std::chrono::zoned_time`, `choose::latest` for a
  gap), `rotation_store.cpp`, and the refusals in the journey store, planning and leasing. Then document migration 20 in
  `docs/database.md`, with the entity diagram.

- [ ] **Step 4: Run the whole suite and see it pass**

  Run: `ctest --preset x64-debug`
  Expected: all tests pass.

- [ ] **Step 5: Commit**

  ```powershell
  git add -A
  git commit -m "Rotations in the database: ships on a complete journey, legs - 1 at most (migration 20, D-328, D-338)"
  ```

### Task 2: rotations.yaml, the rotation's leg facts and the admin fees

**Files:**
- Create: `config/rotations.yaml`, `src/rotation_config.h`, `src/rotation_config.cpp`, `src/rotation_facts.h`,
  `src/rotation_facts.cpp`, `tests/rotation_config_test.cpp`, `tests/rotation_facts_test.cpp`
- Modify: `CMakeLists.txt`, `README.md` (copy `rotations.yaml`), `docs/money.md` (the formula)

**Interfaces:**
- Produces, `rotation_config.h`:
  ```cpp
  struct AdminFeeRates { double perBlockHour = 0, perNm = 0; };
  struct RotationConfig {
      int dispatchHour = 5, dispatchMinute = 30, curfewHour = 23, slackMin = 20, spacingMin = 30, onTimeMin = 15;
      // variation (minutes, or a share for airborne)
      double taxiOutMinusMin = 1, taxiOutPlusMin = 3, taxiOutLongChance = 0.1, taxiOutLongMinMin = 10,
             taxiOutLongMaxMin = 20, taxiInMinusMin = 2, taxiInPlusMin = 3, airborneShare = 0.05,
             groundServiceMin = 3;
      AdminFeeRates narrowbody, widebody;
      double rampHours = 500, shareAtRampEnd = 0;
  };
  // Every key required (happy path, D-099). nullopt with `error` naming the file and key.
  std::optional<RotationConfig> readRotationConfig(const std::filesystem::path& file, std::string* error);
  std::filesystem::path defaultRotationConfigFile();  // dataDir() / "rotations.yaml"
  // ADMIN FEES as a cost line (costLine): (perBlockHour × blockHours + perNm × nm) × the ramp at hoursBefore.
  MoneyLine adminFeeLine(const RotationConfig& c, std::string_view family, double blockHours, double distanceNm,
                         double hoursBefore);
  ```
- Produces, `rotation_facts.h`:
  ```cpp
  struct PhaseOffset { std::string phase; int offsetS = 0; };  // from block out
  struct RotationLeg {
      std::int64_t journeyLegId = 0;
      int seq = 0;
      std::string flightNumber, originIcao, destinationIcao, originZone, destinationZone;
      double distanceNm = 0;
      bool connecting = false;
      LegMeasurement measured;                   // block, taxi, airborne, fuel used, services filled
      int fuelOutLb = 0;                         // the journey flight's block-out fuel
      std::vector<CabinLoad> cabinsFlown;        // the journey flight's passengers per cabin
      int cargoFlownLb = 0;
      std::vector<PhaseOffset> phases;           // the journey flight's phase starts
      std::string originParking, arrivalParking; // the journey flight's gates ("" when none)
      int groundBeforeS = 0;                     // the measured ground time before this leg (with deboarding)
      int prepBeforeS = 0;                       // the same without deboarding (after a night or an idle ship)
  };
  struct RotationFacts {
      std::int64_t journeyId = 0;
      std::string name, family, role;
      bool bellyCargo = true;
      FlightAirplane layout;          // layoutFlightAirplane: cabins, holds, limits, cruise speed
      std::vector<RotationLeg> legs;  // by seq
  };
  std::optional<RotationFacts> rotationFacts(db::Database& db, const Catalog& catalog, std::int64_t journeyId);
  ```

- [ ] **Step 1: Write the failing tests**
  - `RotationConfig.ShippedFileReads`: `config/rotations.yaml` reads, with slack 20, spacing 30, curfew 23 and ramp
    500.
  - `RotationConfig.MissingKeyNamed`: a copy without `slack_min` → `error` contains "slack_min".
  - `RotationFacts.WestCoastHops`:
    - 4 legs. Leg 1 is KSLC–KPHX in America/Denver to America/Phoenix, block 6300 s, fuel out 18,000, 150 economy,
      2,000 lb cargo.
    - Phases start with pushback at 0 and end with arrived at 6300.
    - Leg 2's `groundBeforeS` = (15 + max(20, 15) + 25) × 60 = 3600, and its `prepBeforeS` = 2700.
  - `AdminFees.ReferenceLegNets` (shipped `rates.yaml` and `rotations.yaml`): a 737-800 leg of 1:45 and 560 nm,
    daytime 95% loads and no cargo, priced with `pricePreview` plus `adminFeeLine`.
    - Net $250–$500 at 0 h. Net $1,000–$1,400 at 500 h, and at 800 h too (the ramp stops).
    - A 777-300ER leg of 1:45 and 610 nm: the same windows.
    - The BBJ2 (VIP) reference net is printed with `RecordProperty`. If it falls outside $250–$1,500, add an
      `executive` rate.
  - `AdminFees.LineShape`: category `admin_fees`, label "Admin fees", negative, a multiple of 500, quantities h and nm.

- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R "RotationConfig|RotationFacts|AdminFees"`
  Expected: build errors.

- [ ] **Step 3: Implement** the reader (`config_yaml.h`), `adminFeeLine`, and `rotationFacts`. Use `measureJourney`
  for the measurements, and read the cabins, cargo, fuel out, phases and gates from each leg's flight. Write
  `config/rotations.yaml` with comments in `rates.yaml`'s style. Tune the admin rates until `ReferenceLegNets`
  passes.

- [ ] **Step 4: Run the whole suite and see it pass**

  Run: `ctest --preset x64-debug`
  Expected: all tests pass.

- [ ] **Step 5: Commit**

  ```powershell
  git add -A
  git commit -m "rotations.yaml, a rotation's leg facts and admin fees pinned to D-292's nets (D-333, D-338)"
  ```

### Task 3: The dispatcher

**Files:**
- Create: `src/rotation_dispatch.h`, `src/rotation_dispatch.cpp`, `src/rotation_roll.h`, `src/rotation_roll.cpp`,
  `tests/rotation_dispatch_test.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes: `RotationFacts`, `RotationConfig`, `nextLocalTime`, `localMinuteOfDay`, `rollLoads`.
- Produces, `rotation_roll.h`:
  ```cpp
  // A deterministic roll stream (D-338): splitmix64 seeded with FNV-1a 64 of the key.
  Roll seededRoll(std::string_view purpose, std::int64_t airplaneId, std::int64_t journeyLegId,
                  std::chrono::sys_seconds scheduledOut);
  ```
- Produces, `rotation_dispatch.h`:
  ```cpp
  using Instant = std::chrono::sys_seconds;
  struct GroundInterval { std::string icao; Instant from, to; };  // another ship's, for spacing
  struct DayRequest {
      std::int64_t airplaneId = 0;
      Instant dispatchAt;          // 5:30 local, a block in, or an assign/resume
      Instant readyAt;             // when the ship can first push back
      std::size_t firstLeg = 0;    // index into facts.legs
      std::vector<GroundInterval> others;  // the rotation's other ships' frozen intervals
  };
  struct ScheduledLegPlan {
      std::size_t leg = 0;
      Instant out, in;
      LoadRoll load;
  };
  // The ship's frozen day; empty when its first leg can't depart before the curfew.
  std::vector<ScheduledLegPlan> planDay(const RotationFacts& facts, const RotationConfig& config,
                                        const DayRequest& request);
  // The ship's ground intervals in a planned day (spacing's rule, D-338): the first departure as an instant, the last
  // arrival held for its next ground time.
  std::vector<GroundInterval> groundIntervals(const RotationFacts& facts, const std::vector<ScheduledLegPlan>& day);
  ```

- [ ] **Step 1: Write the failing tests** (`RotationFixture`; no config overrides unless stated)
  - `RotationDispatch.FullDay`: ship 1 at KSLC, dispatched at `2026-12-04T12:30:00Z` (5:30 MST) and ready then.
    Each turn is the fixture's 60 min of ground plus 20 of slack.
    - 6 legs, out at 12:30, 15:35, 18:40, 21:45, 00:50 and 03:55Z (the 5th is KSLC at 5:50 PM MST, the 6th KPHX at
      8:55 PM MST), each arriving 1:45 later.
    - The 7th leg (KOAK at 07:00Z, 11:00 PM PST) isn't added: it's not before the curfew.
  - `RotationDispatch.FiveMinuteGrid`: ready at 12:31:10Z → the first leg is out at 12:35Z.
  - `RotationDispatch.CurfewInOriginZone`: a leg out of KPHX at 22:55 MST is added. One at 23:00 MST is not, and the
    day ends there.
  - `RotationDispatch.ConnectingThroughNight`: legs 2–3 connecting. With leg 2 departing at 22:30 local, leg 3 is
    added at 01:00 local. Both carry leg 2's rolled load, and the cargo is capped at the chain's lowest.
  - `RotationDispatch.FreighterRunsADay`: a freighter layout has legs out at any hour, the last before dispatch +
    24 h.
  - `RotationDispatch.TwoShipsSameAirport`: ship 2 is also at KSLC, with ship 1's day in `others`. The two
    first departures don't clash (an overnight counts only as the departure instant). Ship 2 is held at KSLC until
    its KPHX turn is 30 min clear of ship 1's (14:15–15:35Z), so its first leg is out at 14:20Z. No ground interval
    of either ship at any airport is within 30 min of the other's, and ship 2's day has at least 4 legs.
  - `RotationDispatch.HeldAtPreviousAirport`: a planted interval of another ship at KOAK from 17:40 to 18:40Z holds
    ship 1's leg 2 at KPHX. That leg departs late enough that its arrival is ≥ 19:10Z.
  - `RotationDispatch.LoadsCappedAndBellyOff`: no cabin exceeds 150 and no cargo exceeds 2,000. With `bellyCargo`
    false, every leg's cargo is 0. Two runs give equal loads (seeded).
  - `RotationDispatch.SeededRollStable`: `seededRoll("load", 1, 7, t)` gives the same first three values twice, and
    different ones for airplane 2.

- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R "RotationDispatch"`
  Expected: build errors.

- [ ] **Step 3: Implement** `seededRoll`, `planDay` and `groundIntervals`. Walk the loop from `firstLeg`. The candidate
  out is the later of the ready time and the last arrival plus the ground time plus the slack, on the 5-minute grid,
  then moved for spacing. Apply the curfew or the 24 hours, and roll loads per chain.

- [ ] **Step 4: Run the whole suite and see it pass**

  Run: `ctest --preset x64-debug`
  Expected: all tests pass.

- [ ] **Step 5: Commit**

  ```powershell
  git add -A
  git commit -m "The dispatcher: a ship's frozen day with slack, curfew and spacing (D-329, D-337, D-338)"
  ```

### Task 4: Rolling a leg's timeline

**Files:**
- Create: `src/rotation_timeline.h`, `src/rotation_timeline.cpp`, `tests/rotation_timeline_test.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes: `RotationLeg`, `RotationConfig`, `seededRoll`, `taxiHistory` (via the caller), `ScheduledLegPlan`.
- Produces:
  ```cpp
  struct LegTimeline {
      Instant blockOut, takeoff, landing, blockIn;
      std::vector<std::pair<std::string, Instant>> phases;  // in order, mapped from the journey flight (D-338)
      int fuelOnRecordLb = 0, fuelOutLb = 0, fuelInLb = 0;
  };
  struct TaxiBase { int outS = 0, inS = 0; };  // Dave's medians, or the journey flight's
  // readyAt: the previous arrival plus the varied ground time (or the day's ready time). Never before `scheduledOut`.
  LegTimeline rollTimeline(const RotationLeg& leg, const RotationConfig& config, Instant scheduledOut, Instant readyAt,
                           TaxiBase taxi, int fuelOnBoardLb, const Roll& roll);
  // The ground time before the next leg, each service varied (D-338); `afterLanding` false leaves out deboarding.
  int rollGroundS(const RotationLeg& next, const RotationConfig& config, bool afterLanding, const Roll& roll);
  ```

- [ ] **Step 1: Write the failing tests**
  - `RotationTimeline.NeverBeforeSchedule`: ready 10 min early → `blockOut == scheduledOut`. Ready 10 min late →
    `blockOut == readyAt`.
  - `RotationTimeline.VariationInRange`: over 1,000 seeds:
    - taxi out is within base − 1 min to base + 3 min, or base + 10 to base + 20 min;
    - about 10% are long (8–12%);
    - airborne is within ±5% of the fixture's 95 min;
    - taxi in is ≥ 1 min and within −2 to +3 min.
  - `RotationTimeline.PhasesMappedBySegment`: the phases come out in the journey flight's order. Pushback is at block
    out, takeoff at `takeoff`, cruise at the same share of airborne as in the journey flight, and arrived at
    `blockIn`.
  - `RotationTimeline.Fuel`: 4,000 lb on board → fuel out 18,000. 20,000 on board → fuel out 20,000 (nothing added).
    Fuel in = fuel out − 9,000 × (airborne / journey airborne), rounded.
  - `RotationTimeline.GroundVaried`: `rollGroundS` stays within 60 ± 9 min after landing (three services ± 3) and
    without deboarding within 45 ± 6.

- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R "RotationTimeline"`
  Expected: build errors.

- [ ] **Step 3: Implement** `rollTimeline` and `rollGroundS`, with the rolls drawn in a fixed order: taxi out
  (long? then amount), airborne, then taxi in.

- [ ] **Step 4: Run the whole suite and see it pass**

  Run: `ctest --preset x64-debug`
  Expected: all tests pass.

- [ ] **Step 5: Commit**

  ```powershell
  git add -A
  git commit -m "A background leg's timeline, rolled once with small variation (D-331, D-334, D-338)"
  ```

### Task 5: The engine: days, departures, settling, catch-up

**Files:**
- Create: `src/rotation_engine.h`, `src/rotation_engine.cpp`, `tests/rotation_engine_test.cpp`
- Modify: `src/flight_logs.h`, `src/flight_logs.cpp` (`recordingOpen`), `tests/flight_logs_test.cpp`,
  `src/airline_queries.h`, `src/airline_queries.cpp` (`hoursFlownBefore`), `CMakeLists.txt`

**Interfaces:**
- Consumes: Tasks 1–4.
- Produces:
  ```cpp
  // flight_logs.h: true while the newest flight file's last line isn't flight_finished (Dave is recording, D-330).
  bool recordingOpen(const std::filesystem::path& eventsDir);
  // airline_queries.h: Dave's hours from flights that blocked in before `instant`.
  std::optional<double> hoursFlownBefore(db::Database& db, std::string_view instant);

  // rotation_engine.h
  struct EngineStep { int daysMade = 0, legsDeparted = 0, legsSettled = 0, legsDropped = 0, shipsFreed = 0; };
  class RotationEngine {
  public:
      RotationEngine(db::Database& db, const Catalog& catalog);
      // Moves every rotation ship to `now` (D-330): the earliest due event first, ties by ship number, each event in
      // its own transaction. Rates and config are read once per call. Same rows for one call or many (D-338).
      std::optional<EngineStep> advanceTo(Instant now, const Rates& rates, const RotationConfig& config,
                                          std::string* error);
  };
  ```
  The events per ship:
  - **dispatch:** due at `nextLocalTime(location zone, latest ship_day or active_since, 5, 30)`, or immediately when
    there's no `ship_day` since `active_since`, and never before the last block in. Writes a `ship_day` and its legs.
  - **depart:** due at the leg's out, or later once ready. Rolls and writes `background_leg` with its phases. Drops
    the leg and the day's rest instead when the block out falls in the curfew (passenger, chain start).
  - **settle:** due at `block_in_at`. Writes the money lines, the settlement row and the money-line links, and moves
    the airplane (`location_airport_id`, `fuel_on_board_lb`), all in one transaction.
  - A paused or removing ship that's parked drops its undeparted legs. A removing one is then deleted from
    `rotation_ship`. A paused one makes no days.

- [ ] **Step 1: Write the failing tests** (`RotationFixture`, rotations.yaml's shipped values, an in-memory database)
  - `FlightLogs.RecordingOpen`:
    - no flight files → false;
    - a newest file ending in `flight_accepted` → true;
    - one ending in `flight_finished` → false;
    - a torn last line after `block_in` → true.
  - `RotationEngine.ADay`: ship 1 assigned at `2026-12-04T10:00:00Z` at KSLC.
    - `advanceTo(10:00Z)` makes a day at once (dispatched 10:00Z, during the night in Denver: zero legs).
    - `advanceTo(2026-12-05T10:00:00Z)` makes the 12:30Z day with 6 legs (as `FullDay`). All 6 are departed and
      settled, and the ship is at KOAK (loop legs 1–4, then 1–2) with its rolled fuel in. Its next dispatch, 5:30 AM
      PST on 5 Dec (13:30Z), hasn't come yet.
    - Each leg posted `admin_fees` and the usual lines at its `block_in_at`. Cash = the sum.
    - `flight` has no new rows, and `hoursFlown` is unchanged.
  - `RotationEngine.StepsEqualOneJump`: database A advances to +3 days in one call. Database B advances in 37-minute
    steps. Every rotation table and `ledger_line` hold identical rows (compared as sorted text dumps).
  - `RotationEngine.PausedSpanCatchesUpIdentically`: B stops advancing for 6 h mid-day (as `recordingOpen` would),
    then jumps. It equals A.
  - `RotationEngine.TwoShipsSpaced`: ships 1 and 2 at KSLC. Both days are made at 12:30Z, ship 1's first (lower
    number), and ship 2's first out is 14:20Z (as `TwoShipsSameAirport`).
  - `RotationEngine.RemoveAfterCurrentLeg`: `removeShip` while leg 2 is airborne. Leg 2 settles, the ship is freed at
    KOAK (no `rotation_ship` row), and the day's later legs are gone. Every `background_leg` row is still there.
  - `RotationEngine.PauseStopsAtGate`: paused at the gate, the next leg never departs and no new day is made after
    48 h. `resumeShip` at KOAK and advancing make a day at once from KOAK's leg 3.
  - `RotationEngine.CurfewDropsLateLegs`: config with `taxi_out_long_chance: 1` and a 1-min slack, so delays build.
    The first departure whose block out falls after 11 PM local, and every leg after it that day, has no
    `background_leg` and no `scheduled_leg`. The next day starts from the ship's airport.
  - `RotationEngine.SettleIsOneTransaction`: a test hook fails the airplane update. No `ledger_line`, settlement or
    link was written for that leg. With the hook cleared, the next `advanceTo` settles it once.
  - `RotationEngine.DepartedLegsNeverDeleted`: after a remove, a pause and a curfew drop, the count of
    `background_leg` rows never falls between calls.
  - `RotationEngine.HoursAsOfTheLeg`: a Dave flight settled with `block_in_at` after a leg's block in doesn't change
    that leg's admin fee when catch-up runs after it.

- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R "RotationEngine|FlightLogs"`
  Expected: build errors.

- [ ] **Step 3: Implement** `recordingOpen`, `hoursFlownBefore` and `RotationEngine`. A `Ship` class per rotation
  ship, built from its rows, answers `nextEventAt()` and `apply()`. The money lines go through a
  `postBackgroundLines` sibling of `postFlightLines`, writing `background_leg_money_line`. The test hook is a
  `std::function<bool()>` member that's unset in the app.

- [ ] **Step 4: Run the whole suite and see it pass**

  Run: `ctest --preset x64-debug`
  Expected: all tests pass.

- [ ] **Step 5: Commit**

  ```powershell
  git add -A
  git commit -m "The rotation engine: one stream of events, same rows live or caught up (D-330, D-331, D-338)"
  ```

### Task 6: The worker thread, the app and blocktime-rotations

**Files:**
- Create: `src/rotation_worker.h`, `src/rotation_worker.cpp`, `src/rotations_main.cpp`, `src/demo_rotation.h`,
  `src/demo_rotation.cpp`
- Modify: `src/app_main.cpp`, `src/airline_session.h`, `src/airline_session.cpp` (the store's actions),
  `CMakeLists.txt` (`blocktime-rotations`, windeployqt untouched), `README.md` (the tool), `tests/qt/...`
  (`RotationWorkerTest`)

**Interfaces:**
- Consumes: `RotationEngine`, `recordingOpen`, `readRotationConfig`, `readRates`.
- Produces:
  ```cpp
  // rotation_worker.h: lives on its own QThread with its own database connection (openAirlineDatabase).
  class RotationWorker : public QObject {
      Q_OBJECT
  public:
      RotationWorker(std::filesystem::path database, std::filesystem::path logDir, std::filesystem::path ratesFile,
                     std::filesystem::path configFile, Catalog catalog, std::function<Instant()> clock);
  public slots:
      void start();     // opens the connection, starts the 60 s timer, advances once
      void advance();   // also invoked (queued) after Assign and Resume: "planned at once"
  signals:
      void advanced(int legsDeparted, int legsSettled, int daysMade);  // only when something changed
      void problem(QString text);  // the config or rates didn't read; "" when they read again
  };
  // demo_rotation.h: --demo's rotation: Demo Pacific with two ships, run forward two days in the scratch copy.
  bool seedDemoRotation(db::Database& db, const Catalog& catalog, std::string* error);
  ```
  - `AirlineSession` gains `assignShip`, `pauseShip`, `resumeShip`, `removeShip`, `setBellyCargo` and `rotation(id)`.
  - `app_main` starts the worker after `AirlineSession::open`. On `advanced` it resets Fleet, the ledger, the
    journeys list and the open journey page. A scratch run (`--grab` without `--demo`) runs the worker on the copy.
  - `blocktime-rotations [--days N] [--assign "<journey>" <ship>]... [--check-steps]`:
    - copies `dataDir()` to a temp scratch folder (`seedDataDir`, no events) and assigns the ships;
    - advances N days (default 3) from now and prints each ship's days, one line per leg: `Ship 3  Thu 4 Dec
      CCR1301 KSLC-KPHX  sched 5:30-7:15 AM  act 5:32-7:21 AM  +6  net +$412`;
    - prints the totals: legs, on time (the share), net;
    - `--check-steps` also runs the same span in 30-minute steps on a second copy and prints "steps match" or the
      first difference;
    - deletes the copies at exit.

- [ ] **Step 1: Write the failing test** `RotationWorkerTest.SkipsWhileRecording` (Qt test, a temp data folder with
  the fixture's airline):
  - with a flight file ending in `flight_accepted`, `advance()` emits nothing and writes no rows;
  - after `flight_finished` is appended, `advance()` emits `advanced` with `daysMade >= 1`.

- [ ] **Step 2: Run it and see it fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R RotationWorker`
  Expected: build error.

- [ ] **Step 3: Implement** the worker, the session's actions, the app wiring, `seedDemoRotation` and
  `blocktime-rotations`. Then document the tool and `rotations.yaml` in `README.md`.

- [ ] **Step 4: Run the suite, then the tool on a scratch copy of Dave's airline**

  Run: `ctest --preset x64-debug`, then
  `build\x64-debug\blocktime-rotations.exe --days 3 --assign "West Coast Hops - Reverse Rotation" <an idle 737-800 Economy ship at one of its airports> --check-steps`
  Expected: the tests pass. About 7 legs a day per ship, the first out at 5:30 AM local. Most legs end within 15 min
  of schedule, the nets fall within the reference window's ballpark, and the run prints "steps match". If Dave has no
  idle ship of that layout there, use `--demo`'s rotation instead and note it in progress.

- [ ] **Step 5: Commit**

  ```powershell
  git add -A
  git commit -m "Ships fly in the background: the worker thread, its minute timer and blocktime-rotations (D-330)"
  ```

### Task 7: Money's grouped lines

**Files:**
- Modify: `src/airline_queries.h`, `src/airline_queries.cpp` (`listLedger`), `src/ledger_model.h`,
  `src/ledger_model.cpp`, `qml/MoneyPage.qml`, `tests/airline_queries_test.cpp` (or the existing ledger test),
  `tests/qt/ledger_model_test.cpp`

**Interfaces:**
- Produces:
  ```cpp
  struct LedgerLeg { std::string blockInAt, text; Cents netCents = 0; };  // "Ship 3 KPHX–KOAK"
  struct LedgerView {
      std::string postedAt, text;  // a group: its last leg's block in; "West Coast Hops - Reverse · 4 Dec · 11 legs"
      Cents amountCents = 0;
      std::vector<LedgerLeg> legs;  // empty for Dave's own lines
  };
  // Dave's lines as before. Background legs as one entry per rotation per local day of block in (displayZone), by
  // their latest block in, with its legs newest first.
  std::vector<LedgerView> listLedger(db::Database& db, const std::chrono::time_zone* zone = displayZone());
  ```
  `LedgerModel` gains roles `KindRole` ("line", "group", "leg") and `ExpandedRole`, plus `Q_INVOKABLE void
  toggle(int row)`. The legs appear as rows under an expanded group.

- [ ] **Step 1: Write the failing tests**
  - `Ledger.GroupsBackgroundLegs`: two legs of one rotation settled on 4 Dec (Pacific time) and one on 5 Dec, plus a
    Dave flight:
    - three entries plus Dave's lines, by time;
    - the 4 Dec group reads "West Coast Hops - Reverse · 4 Dec · 2 legs", with its amount the sum of both legs' lines;
    - its legs read "Ship 1 KSLC–KPHX".
  - `LedgerModel.ToggleShowsLegs`: a group row toggled shows its 2 leg rows under it, and toggled again hides them.
    The cash is unchanged.

- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R "Ledger"`
  Expected: failures.

- [ ] **Step 3: Implement** the query, the model and the QML: a group row with a chevron, and leg rows indented in
  `Theme.textMuted`, with colours and sizes from Theme.

- [ ] **Step 4: Run the suite and check by eye**

  Run: `ctest --preset x64-debug`, then
  `build\x64-release\BlockTime.exe --demo --page 4 --grab <scratch folder>\money.png` (page 4 is Money).
  Expected: the tests pass, and the grab shows Demo Pacific's daily groups among the lines.

- [ ] **Step 5: Commit**

  ```powershell
  git add -A
  git commit -m "Money groups background legs: one line per rotation per day (D-337)"
  ```

### Task 8: The rotation's page and the Fleet card

**Files:**
- Create: `src/rotation_history.h`, `src/rotation_history.cpp`, `tests/rotation_history_test.cpp`,
  `qml/RotationSection.qml`
- Modify: `src/journey_page.h`, `src/journey_page.cpp` (the rotation's facts), `src/journey_page_model.h`,
  `src/journey_page_model.cpp`, `qml/JourneyPage.qml`, `src/fleet_model.h`, `src/fleet_model.cpp`,
  `qml/FleetCard.qml`, `src/app_main.cpp`, `tests/journey_page_model_test.cpp`, `tests/qt/fleet_model_test.cpp`

**Interfaces:**
- Produces:
  ```cpp
  // rotation_history.h
  struct HistoryLeg { std::string flightNumber, originIcao, destinationIcao, scheduledIn, blockIn, shipLabel;
                      bool onTime = false; Cents netCents = 0; };
  struct HistoryDay { std::string date; std::vector<HistoryLeg> legs; int onTime = 0; Cents netCents = 0; };
  // The settled background legs by Dave's local day, newest first (D-338).
  std::vector<HistoryDay> rotationHistory(db::Database& db, std::int64_t journeyId, int onTimeMin,
                                          const std::chrono::time_zone* zone = displayZone());
  ```
  - `JourneyPageFacts` gains `std::optional<RotationView> rotation`, `std::vector<LayoutShip> canJoin`,
    `std::vector<HistoryDay> history` and `std::string rotationProblem`.
  - `JourneyPageModel` gains `Q_PROPERTY(QVariantMap rotation)`:
    - `{shown, problem, canAssign, assignText ("Assign ship"), choosing, choices: [{airplaneId, text}],`
      `offersBellyCargo, bellyCargo, shipsText ("2 of 3 ships"), ships: [{airplaneId, text, state, canPause,`
      `canResume, canRemove}], days: [{text, sub, money, negative, legs: [{text, money, late}]}]}`;
    - `Actions` gains `assign`, `pauseShip`, `resumeShip`, `removeShip` and `bellyCargo`;
    - Q_INVOKABLEs: `chooseRotationShip()`, `assignShip(id)`, `pauseShip(id)`, `resumeShip(id)`, `removeShip(id)` and
      `setBellyCargo(bool)`. Each emits `journeyChanged` and asks the worker to advance.
  - `FleetState` gains `std::map<std::int64_t, RotationCardState> rotationByAirplane` (`name`, `paused`). A card's
    `group` is "rotation" for those ships, and an active one's main action is "" with text "Flying <name>".

- [ ] **Step 1: Write the failing tests**
  - `RotationHistory.ByDayOnTime`: three legs settled. One arrived 16 min after `scheduled_in_at`, and two within
    15. → one day with `onTime == 2` and `netCents` the sum of its money lines.
  - `JourneyPageModel.RotationSection`:
    - a complete journey with two ships (one paused) shows `shipsText` "2 of 3 ships";
    - Ship 2's text is "Ship 2 · Paused · at KOAK", with `canResume` true and `canPause` false;
    - `assignShip(3)` calls the action with (journey, 3);
    - a refusal sets `message`;
    - a journey that isn't complete has `rotation.shown` false.
  - `JourneyPageModel.RotationDays`: a day reads "Thu 4 Dec", with sub "7 legs · 6 on time" and money "+$2,940". A
    late leg has `late` true.
  - `JourneyPageModel.DeleteRefusedWithRotation`: `canDelete` is false with rotation ships or history.
  - `FleetModel.RotationCard`: an active rotation ship's card has group "rotation", the ribbon "West Coast Hops -
    Reverse" and no main action. A paused one keeps its fly action.

- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R "RotationHistory|JourneyPageModel|FleetModel"`
  Expected: failures.

- [ ] **Step 3: Implement** the history, the facts, the model, `RotationSection.qml` (under the header of a complete
  journey's page, in `Theme.rotation`), the Fleet card's state, and the app wiring of the actions to `AirlineSession`
  and the worker.

- [ ] **Step 4: Run the suite and check by eye**

  Run: `ctest --preset x64-debug`; `cmake --build --preset x64-release`;
  `build\x64-release\BlockTime.exe --demo --journey "Demo Pacific" --grab <scratchpad>\rotation.png`, and the same
  with `--page 2` (Fleet).
  Expected: the tests pass. The grabs show the Rotation section (two ships, the day rows) and the teal border and
  ribbon on Demo Pacific's ships.

- [ ] **Step 5: Commit**

  ```powershell
  git add -A
  git commit -m "The rotation's page and Fleet's rotation cards (D-328, D-338)"
  ```

### Task 9: Version, docs, release check and review

**Files:**
- Modify:
  - `CMakeLists.txt` (`project(blocktime VERSION 0.31.0 ...)`);
  - `docs/rotations.md` (an "As built in 21" section), `docs/roadmap.md` (21 **Done**), `docs/database.md`
    (migration 20, checked);
  - `docs/decisions.md` (D-338, plus calls made while building);
  - `docs/progress.md`, `README.md`.

- [ ] **Step 1:** Set the version to 0.31.0.
- [ ] **Step 2: Build both presets and run the tests**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug; cmake --build --preset x64-release; ctest --preset x64-release`
  Expected: no warnings, every test passes in both, and qmllint reports only ReplayBar's old line.
- [ ] **Step 3: Release checks** by eye:
  - `--demo --grab` of Money, Fleet and Demo Pacific's page;
  - `blocktime-rotations --days 3 --check-steps` on Dave's airline (scratch), with its output pasted into the
    progress entry.
- [ ] **Step 4: Review.** Run `requesting-code-review` with a fresh reviewer, then `receiving-code-review`. Fix the
  Critical and Important findings, and list the minor ones in progress. Ask the reviewer specifically about Review
  Focus 1–5 and the RESTRICT guard on departed legs.
- [ ] **Step 5: Docs.**
  - Write "As built in 21" in `docs/rotations.md`.
  - Add the progress entry. It needs "On your next run you should see" (Assign ship on West Coast Hops, the ship's
    card turning teal, money groups appearing over the next day) and anything unverified. No sim test is needed: the
    engine never talks to the sim. The one thing to watch on a real flight is that nothing moves while recording.
  - Add D-338's building calls (Proposed).
- [ ] **Step 6: Commit and push** (D-121: the session that finishes a milestone pushes `main`)

  ```powershell
  git add -A
  git commit -m "0.31.0: milestone 21, the rotation engine (D-328 to D-338)"
  git push origin main
  ```
