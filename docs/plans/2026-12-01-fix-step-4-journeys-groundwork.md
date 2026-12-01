# Fix step 4 — groundwork for Journeys Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** the three groundwork items from the technical review, built before milestone 19 as Dave chose (D-300):
settled flights keep their track in the database, thinned by shape (review 2.3); one plain-C++ `LiveFlight` that the
Live page's models read instead of keeping their own copies (3.3); and `Recorder::run` split into a testable
`FlightSession` with a test that re-records one of Dave's logs (3.5).

**Architecture:** three independent parts, built in order A → B → C, each ending green.
- **A, tracks:** a new core module `flight_track` (read a flight's positions from its log lines, Douglas–Peucker
  thinning), migration 17 (`flight_track`, `flight_track_point`), the track written in the settling transaction, a
  startup backfill from the logs on disk, and Flights reading tracks from the database instead of re-parsing every
  log on a worker thread (`flight_history.*` goes away).
- **B, LiveFlight:** a core class holding the flight on show, its times, phase, route progress, plan timeline,
  pre-flight log and predictions. `RecorderBridge` owns one and feeds it first thing in every `apply*`, so every signal
  the bridge emits sees it updated; `DashboardHeader`, `PreFlightModel` and `InFlightModel` read it.
- **C, the recorder:** `EventSink` (the outbox, plain writes and the observer, with the durability rules in one place)
  and `FlightSession` (the detectors, tracker and monitors, one method per decoded record) in `blocktime-core`;
  `Recorder::run` keeps only the `EventLog`, `SimConnection`, the loop and one-line callbacks.

Behaviour stays the same except the thinner tracks. Parts B and C are refactors: the existing tests are the guard,
and the new tests pin the ordering rules as they are today.

**Tech Stack:** C++20 (MSVC), SQLite through the sqlite3 C API, nlohmann/json, Qt 6 / QML, GoogleTest.

**Spec:** `docs/reviews/2026-11-27-technical-review.md` findings 2.3, 3.3 (with 3.1) and 3.5 (with 1.7, already
fixed by D-227), and D-300 (`docs/decisions.md`). The review's file:line references are from 0.16.0 and out of date;
the current ones are below. Specs updated as each task lands: `docs/database.md`, `docs/recorder.md`,
`docs/dashboard.md` (if it names the models' wiring), `docs/design.md` §16 if it mentions where tracks come from.

## Global Constraints

- No warnings at `/W4 /permissive- /utf-8`; `x64-debug` and `x64-release` both build and pass `ctest` (Dave runs the
  release build).
- `blocktime-app_qmllint` reports only ReplayBar's old info line. No QML change is planned beyond what Task 5 needs.
- Plain C++ in `blocktime-core` with GoogleTest tests in `blocktime-tests`; Qt-only code tested in
  `blocktime-qt-tests`. `blocktime-tests` links only `blocktime-core`, so anything it tests must live there.
- Database rules (CLAUDE.md, D-078, D-090): `STRICT`, `NOT NULL` by default, `CHECK` for ranges, foreign keys with an
  explicit `ON DELETE`, an index on every foreign key that isn't a primary key's first column, history written once.
  Migration 17 runs in the migration runner's transaction; `openAirlineDatabase` already backs the file up first
  (`blocktime.before-schema-17.db`).
- History is never rewritten: settled flights, the ledger and the measurements stay as they are. The backfill only
  adds `flight_track` rows for flights that have none.
- The event log is never changed or deleted (D-008, D-224). It stays the full record; settling, crash recovery, the
  debrief, Replay and audits keep reading it.
- Never invent sim behaviour (D-174): no SimVar or SimConnect behaviour changes in this plan.
- Version 0.24.0 (`project(blocktime VERSION 0.24.0 …)` in `CMakeLists.txt`).
- Commit messages say why and cite D-300 / D-301; end with the `Co-Authored-By` line.

## Decisions (logged while planning)

**D-301 (Claude, Proposed) — the calls in this plan**, written to `docs/decisions.md` with the plan:

1. **Two tables.** `flight_track` (one row per flight: `distance_m`, `max_alt_ft`) and `flight_track_point`
   (`seq`, `lat`, `lon`, `alt_ft`). Distance is summed over every sample before thinning, in whole metres; the
   highest altitude is from telemetry only, as today. A flight with no `flight_track` row has no track (its log
   wasn't found) and the map draws the two airports, as it does now.
2. **Thinning.** Douglas–Peucker with a 10 m tolerance on the ground track (lat/lon). The first and last points, and
   both points on either side of every altitude-band change (`track_bands`), are always kept, so the map's colours
   change where they did. Over 2,000 points after thinning: run again with the tolerance doubled until it fits. The
   25 m spacing filter goes (Douglas–Peucker drops those points anyway).
3. **The backfill** runs at startup in `SettlementCoordinator::check`, after `recordDeboardings`: every flight with
   no `flight_track` row whose log file is found gets one. It's idempotent; flights whose log is missing are looked
   up again each start (a directory listing, cheap).
4. **Flights reads tracks from the database.** `loadFlightHistory`, the track worker thread, the `loading` property
   and `flight_history.*` are removed; `TrackPoint` moves to `flight_track.h`. This supersedes the "tracks still come
   from the log" part of D-060 and D-111.
5. **`LiveFlight` lives in `RecorderBridge`** and is fed at the top of `applySample`, `applyBlockEvent` and
   `applyFlightEvent`, before any signal. The planned view reaches it through `FlightSource`: its base constructor
   connects its own `changed` to `RecorderBridge::setPlannedFlight` before anyone else can connect, so the bridge's
   copy is current when the other listeners run. The header's "summary from the database at startup" lookup moves
   to the bridge (`setSettledLookup`).
6. **Out of scope:** review 3.4 (stages, status and the pill into `LiveFlight`; shared JSON), `FlightWatcher`'s own
   airborne and phase, `FlightStages`' and `StatusLines`' phase copies, and the recorder's known gaps (telemetry and
   `telemetry.writeLatest()` written directly, `sim_stopped` told on disconnect without a line, `phase_changed
   arrived` written after `block_in` is told, the exit drain not telling the observer). Parts B and C keep
   behaviour and pin these with tests; fixing them is a later choice.
7. **`RecorderObserver` and `ConnectionState`** move from `recorder.h` to a new core header `recorder_observer.h`,
   so `EventSink` and `FlightSession` can be in `blocktime-core`. `TelemetryLogger` moves from `recorder.cpp`'s
   anonymous namespace into `flight_session.cpp`.
8. **The `LiveFlight` test fixture** in `tests/qt_models_test.cpp:746` (a `YourFlightModel` rig) is renamed
   `YourFlightRig` so it doesn't clash with `blocktime::LiveFlight`.

## Current facts the tasks rely on

- Schema is at version 16 (`airline_db.h:18`, `kAirlineSchemaVersion`); migrations are `kMigrationN` strings in
  `src/airline_db.cpp`, registered in `kMigrations` (cpp:691-697), and must sit before the `#undef BT_INSTANT` /
  `BT_DATE` lines (cpp:688-689). Per-flight child tables use `flight_id INTEGER NOT NULL REFERENCES flight ON DELETE
  CASCADE` with a composite key (`flight_phase`, cpp:253-260). `tests/airline_db_test.cpp:81`
  `EmptyDatabaseMigratesTo16` asserts the version.
- `flight.log_flight_id` (UNIQUE) equals the log's `flight_id` and `FlightRecord::flightId`.
- `settleFlight` (`flight_settlement.cpp:168-304`) writes everything in one `db::Transaction`; the debrief sits behind
  `SAVEPOINT debrief`. `flown.lines` comes from `loadFlightEvents(logDir, logFlightId)` and starts at the top of the
  flight file (`flight_accepted`), not at `block_out`, and ends at this flight's `block_in`.
- Telemetry position keys: `lat`, `lon`, `alt_ft`; `block_out` and `block_in` carry `lat`, `lon` and `flight_id`.
- `FlightListModel` uses only `track`, `distanceNm` and `maxAltFt` from `FlightRecord`; QML calls
  `flights.track(i)` and `flights.trackRuns(i)` (`FlightsPage.qml:32-33`, `YourFlightPage.qml:57-58`) and refreshes on
  `onTracksChanged`. No QML reads the `distanceNm`/`maxAltFt` roles or `loading`. The summary's "FL350 · 812 nm"
  line takes `distanceNm` (`flight_list_model.cpp:425-429` → `summaryReadouts`).
- Live models: `DashboardHeader(RecorderBridge&, FlightSource&, QString icao, QString name, SettledFlight, QObject*)`,
  `PreFlightModel(RecorderBridge&, FlightSource&, QObject*)`, `InFlightModel(RecorderBridge&, FlightSource&, int
  vipAttendantsTimes, const DashboardHeader* header = nullptr, QObject*)`. They are built in `app_main.cpp:591-601`
  (live and demo) and in `ReplaySession::makeBridge()` (`replay_session.cpp:59-74`). `InFlightModel::predicted()`
  (cpp:274) reads `header_->predictions()`; the header's new-flight key is `dashboard_header.cpp:36-40`; liftoff and
  touchdown handling cpp:162-173; `refreshFlight` cpp:61-109.
- Recorder: `Recorder::run` is `recorder.cpp:173-462`; `TelemetryLogger` cpp:53-104, `logBlockEvent` cpp:108-118,
  `blockEvent` lambda cpp:257-284, the sample callback cpp:305-328, the loop cpp:378-446, exit cpp:448-461.
  `SimConnection` callback types are in `sim_connection.h:41-52`. Detectors, tracker and monitors already return
  values and are tested in `blocktime-tests`; nothing tests `run()`.
- Fixtures: `tests/data/flight-ksan-ksjc` (every telemetry field, one line in five away from events) and
  `tests/data/flight-kbfi-kpdx` (full fields, 940 of 2,473 lines), reached through `tests/log_fixture.h`. The
  klas-ksan fixture has no positions and can't be used for tracks or re-recording. Fast samples aren't logged, so a
  re-recorded log can't reproduce `touchdown` or `bounces`.

## Review Focus

1. **A flight file with a second flight in it, or telemetry before `block_out`** (the lead-in): the track must start
   at the `block_out` whose `flight_id` matches and stop at its `block_in`. Task 1's `ReadsOnlyThisFlight` pins it.
2. **The backfill on Dave's real data:** old split-window logs (before 16b) and flights whose log can't be found must
   not stop startup or settle anything twice. Task 4's `MissingLogIsSkipped` and `RunsTwiceAddsNothing`, and Task 4's
   grab on a scratch copy of Dave's airline.
3. **A track that never left the gate** (an interrupted or zero-distance flight): thinning returns at least the first
   and last point, never an empty or one-point line. Task 1's `TwoPointsStayTwo` and `StationaryCollapses`.
4. **The order of the Live models' construction:** after Part B, building `InFlightModel` before `DashboardHeader`
   must give the same readouts. Task 8's `InFlightModel.OrderOfConstructionDoesNotMatter`.
5. **Settling with a log that can't produce a track** must still settle the money. Task 3's
   `SettlesWithoutATrack`.

---

## Part A — tracks in the database

### Task 1: `flight_track`: read a flight's positions and thin them by shape

**Files:**
- Create: `src/flight_track.h`, `src/flight_track.cpp` (add to `blocktime-core` in `CMakeLists.txt`)
- Modify: `src/track_bands.h` (include `flight_track.h` instead of `flight_history.h`; add `AltitudeBand
  bandOf(double altFt, double maxAltFt)` and use it inside `altitudeRuns`)
- Modify: `src/flight_history.h` (include `flight_track.h`; `TrackPoint` is defined there now — the file is deleted in
  Task 5)
- Test: `tests/flight_track_test.cpp` (add to `blocktime-tests`)

**Interfaces:**
- Produces (namespace `blocktime`):
  ```cpp
  struct TrackPoint { double lat = 0; double lon = 0; double altFt = 0; };   // moved from flight_history.h
  struct FlownTrack {
      std::vector<TrackPoint> points;  // block_out position, every telemetry position, block_in position
      double distanceM = 0;            // summed over every point, before thinning
      double maxAltFt = 0;             // telemetry only
  };
  inline constexpr double kTrackToleranceM = 10.0;
  inline constexpr std::size_t kMaxTrackPoints = 2000;
  // The positions from this flight's block_out (matching flight_id) to its block_in; nullopt without that block_out.
  std::optional<FlownTrack> readFlownTrack(const std::vector<LogLine>& lines, std::string_view logFlightId);
  // Douglas–Peucker on lat/lon; keeps the ends and both sides of every altitude-band change; at most maxPoints.
  std::vector<TrackPoint> thinTrack(const std::vector<TrackPoint>& points, double toleranceM = kTrackToleranceM,
                                    std::size_t maxPoints = kMaxTrackPoints);
  ```

- [ ] **Step 1: Write the failing tests** in `tests/flight_track_test.cpp`. Build points with a helper
  `line(n, fromLat, fromLon, toLat, toLon, altFt)`; lines with `LogLine{ts, type, data}`.
  - `FlightTrack.StraightLineKeepsEnds`: 1,000 evenly spaced points on a 50 km line at one altitude → `size() == 2`,
    first and last equal the input's.
  - `FlightTrack.CornerKept`: two 1 km legs at right angles, 500 points each → 3 points, the middle one is the corner.
  - `FlightTrack.SmallWobbleDropped`: a 2 km line with every other point offset 4 m sideways → 2 points.
  - `FlightTrack.LargeWobbleKept`: the same with 30 m offsets → every offset point kept.
  - `FlightTrack.BandChangesKept`: a 100 km straight climb from 0 to 35,000 ft, 2,000 points →
    `altitudeRuns(thinTrack(p))` has the same bands in the same order as `altitudeRuns(p)`, and each run after the
    first starts at the same lat/lon as in the raw runs.
  - `FlightTrack.CapRaisesTolerance`: 10,000 points zigzagging ±50 m → `size() <= 2000`, ends kept.
  - `FlightTrack.TwoPointsStayTwo`: 2 points → 2; `FlightTrack.StationaryCollapses`: 500 identical points → 2.
  - `FlightTrack.EveryRawPointWithinTolerance`: `readFlownTrack(loadFlightEvents(kKsanKsjcDir, <its id>), <id>)`,
    thinned → every raw point is within 10.5 m of the thinned polyline (perpendicular distance to the nearest
    segment, same projection as the code), and the thinned size is under half the raw size. Away from the band
    anchors only; band anchors are exact points anyway.
  - `FlightTrack.ReadsOnlyThisFlight`: lines = telemetry (lead-in), `block_out` of flight "A", telemetry, `block_in`
    "A", `block_out` "B", telemetry, `block_in` "B"; reading "B" → its block_out position first, its block_in
    position last, none of A's points; altFt 0 at both ends.
  - `FlightTrack.DistanceAndMaxAltitude`: three points 1 km apart plus the block positions → `distanceM` within 1 m
    of the hand sum; `maxAltFt` the highest telemetry `alt_ft`, block positions not counted.
  - `FlightTrack.NoBlockOutIsNone`: lines without a matching `block_out` → `nullopt`.

- [ ] **Step 2: Run them to see them fail**
  Run: `cmake --build --preset x64-debug` (through the dev shell)
  Expected: the build fails on the missing `flight_track.h`.

- [ ] **Step 3: Implement `readFlownTrack` and `thinTrack`** in `src/flight_track.cpp`.
  `readFlownTrack` mirrors `flight_history.cpp`'s `OpenFlight::addPoint` without the 25 m filter (distance with
  `geo.h` `distanceMeters`). `thinTrack`, iteratively (a stack, not recursion; flights can be 36,000 points):
  ```
  maxAlt = max altFt over points
  keep[first] = keep[last] = true
  for i in 1..n-1: if bandOf(p[i].altFt, maxAlt) != bandOf(p[i-1].altFt, maxAlt): keep[i-1] = keep[i] = true
  anchors = indices with keep set, in order
  for each pair of consecutive anchors (a, b): douglasPeucker(a, b, tol)  // marks keep[] between them
  result = points with keep set
  while result.size() > maxPoints: tol *= 2; redo from "for each pair" with keep reset to the anchors
  ```
  The deviation is the perpendicular distance in metres from a point to the chord (a, b), in a local projection
  centred on the chord: x = Δlon · cos(mean lat of a and b) · R, y = Δlat · R (R = 6,371,000 m); a zero-length chord
  uses the distance to a. Deviations above `tol` split the chord at the worst point.

- [ ] **Step 4: Run the tests**
  Run: `ctest --preset x64-debug -R "FlightTrack|TrackBands|FlightHistory"`
  Expected: all pass (the old `FlightHistory` tests still pass; `TrackPoint` only moved).

- [ ] **Step 5: Commit**: `flight_track: a flight's positions from its log, thinned by shape (D-300, D-301)`.

### Task 2: migration 17, the track tables

**Files:**
- Modify: `src/airline_db.h` (`kAirlineSchemaVersion = 17`), `src/airline_db.cpp` (`kMigration17`, registered)
- Test: `tests/airline_db_test.cpp`
- Modify: `docs/database.md` (status line, the mermaid diagram, a new section "Fix step 4: tracks (migration 17,
  schema version 17)")

**Interfaces:**
- Produces: tables
  ```sql
  CREATE TABLE flight_track (
    flight_id INTEGER PRIMARY KEY REFERENCES flight ON DELETE CASCADE,
    distance_m INTEGER NOT NULL CHECK (distance_m >= 0),
    max_alt_ft INTEGER NOT NULL CHECK (max_alt_ft BETWEEN -2000 AND 200000)
  ) STRICT;
  CREATE TABLE flight_track_point (
    flight_id INTEGER NOT NULL REFERENCES flight_track ON DELETE CASCADE,
    seq INTEGER NOT NULL CHECK (seq >= 0),
    lat REAL NOT NULL CHECK (lat BETWEEN -90 AND 90),
    lon REAL NOT NULL CHECK (lon BETWEEN -180 AND 180),
    alt_ft INTEGER NOT NULL CHECK (alt_ft BETWEEN -2000 AND 200000),
    PRIMARY KEY (flight_id, seq)
  ) STRICT;
  ```
  (The altitude range is the telemetry junk filter's, D-025.)

- [ ] **Step 1: Write the failing tests**: rename `EmptyDatabaseMigratesTo16` → `EmptyDatabaseMigratesTo17` asserting
  `kAirlineSchemaVersion == 17`; add `Migration17AddsTracks` (migrate a database to 16 with a settled flight from
  the existing helpers, then to 17: both tables exist and are empty; inserting a point for a flight with no
  `flight_track` row fails on the foreign key; deleting the `flight_track` row deletes its points; `lat = 91` fails).
- [ ] **Step 2: Run them to see them fail**: `ctest --preset x64-debug -R AirlineDb` → the two tests fail.
- [ ] **Step 3: Add `kMigration17`** with a comment header citing fix step 4, D-300 and D-301.
- [ ] **Step 4: Run** `ctest --preset x64-debug -R "AirlineDb|Migration"` → pass, including `MigratingTwiceIsANoOp`.
- [ ] **Step 5: Update `docs/database.md`** (two tables with the column tables in the house style; the diagram gets
  `flight ||--o| flight_track` and `flight_track ||--o{ flight_track_point`; a **History:** note: written once, when
  the flight settles or by the backfill).
- [ ] **Step 6: Commit**: `Migration 17: settled flights' tracks (D-300, D-301)`.

### Task 3: settling writes the track; reading it back

**Files:**
- Modify: `src/flight_track.h/.cpp` (database functions; `flight_track.cpp` may include `db.h`)
- Modify: `src/flight_settlement.cpp` (after the services loop, ~line 265)
- Test: `tests/flight_track_test.cpp`, `tests/flight_settlement_test.cpp`

**Interfaces:**
- Consumes: Task 1's `readFlownTrack`, `thinTrack`; Task 2's tables.
- Produces:
  ```cpp
  // One flight_track row and its thinned points. Runs inside the caller's transaction.
  bool writeFlightTrack(db::Database& db, std::int64_t flightId, const FlownTrack& track, std::string* error);
  struct StoredTrack { std::vector<TrackPoint> points; double distanceM = 0; double maxAltFt = 0; };
  std::optional<StoredTrack> readFlightTrack(db::Database& db, std::string_view logFlightId);  // nullopt: none
  ```
  `writeFlightTrack` thins `track.points` itself, rounds `alt_ft` and `distance_m` to integers, writes points with
  `seq` from 0.

- [ ] **Step 1: Write the failing tests**:
  - `FlightTrack.WriteThenRead`: a settled flight from `test_airline.h`'s helpers, write a 1,000-point straight track
    → `readFlightTrack(db, logFlightId)` has 2 points, distance and max altitude as written (rounded).
  - `FlightTrack.ReadWithoutRowIsNone`.
  - `FlightSettlement.SettlingStoresTheTrack`: settle the ksan-ksjc fixture flight the way the existing settlement
    tests do → a `flight_track` row exists with `distance_m` within 1 m of `readFlownTrack(...)->distanceM` and
    between 2 and 2,000 points.
  - `FlightSettlement.SettlesWithoutATrack`: `flown.lines` with no `block_out` line → the flight and its money
    settle; no `flight_track` row.
- [ ] **Step 2: Run them to see them fail** (`-R "FlightTrack|FlightSettlement"`): missing functions.
- [ ] **Step 3: Implement** the two functions, then in `settleFlight`: `if (auto t = readFlownTrack(flown.lines,
  flown.logFlightId))` → `SAVEPOINT track` / `writeFlightTrack` / release, or roll back to the savepoint and carry on
  (the same pattern as the debrief's savepoint: a bad track never blocks the money).
- [ ] **Step 4: Run** the same filter → pass; then the whole `blocktime-tests` suite.
- [ ] **Step 5: Commit**: `Settling stores the flight's track in the same transaction (D-301)`.

### Task 4: the startup backfill

**Files:**
- Modify: `src/flight_track.h/.cpp`, `src/settlement_coordinator.cpp` (`check`, after `recordDeboardings`)
- Test: `tests/flight_track_test.cpp`

**Interfaces:**
- Consumes: Task 3's `writeFlightTrack`; `flightLogFor(eventsDir, logFlightId)` (`flight_logs.h`),
  `loadFlightLines(file, logFlightId)` (`flight_events.h`).
- Produces: `int backfillFlightTracks(db::Database& db, const std::filesystem::path& eventsDir, std::string* error);`
  — returns how many flights got a track. One transaction per flight, so one bad log costs only its own track.
  Selects `flight_id, log_flight_id FROM flight WHERE flight_id NOT IN (SELECT flight_id FROM flight_track)`.

- [ ] **Step 1: Write the failing tests** (temporary events dir; `copyFixtureAs` for the ksan-ksjc log; a flight
  row inserted with the fixture's `log_flight_id` through the existing settlement helpers or a direct insert):
  - `FlightTrackBackfill.FillsAFlightFromItsLog` → returns 1; the row's distance equals `readFlownTrack`'s.
  - `FlightTrackBackfill.RunsTwiceAddsNothing` → the second call returns 0; point count unchanged.
  - `FlightTrackBackfill.MissingLogIsSkipped` → a flight whose log isn't there: returns 0, no error, no row.
  - `FlightTrackBackfill.LeavesStoredTracksAlone` → a flight that already has a track keeps its rows.
- [ ] **Step 2: Run them to see them fail.**
- [ ] **Step 3: Implement**, and call it from `SettlementCoordinator::check` after `recordDeboardings`, logging the
  count to the feed only when it is above 0 (`"Stored the tracks of N flights from their logs."`).
- [ ] **Step 4: Run** `-R FlightTrack` → pass; then the whole suite.
- [ ] **Step 5: Check on Dave's data, read-only:** build x64-release and run `BlockTime.exe --grab <png> --page 1`
  (Flights; it runs on a scratch copy, D-226). Then open the scratch copy read-only with sqlite3
  (`file:...?mode=ro`) and check: every flight that has a log has a `flight_track` row, and the point counts are
  well under 2,000 for flights under 3 h. Expected: the Flights map in the grab looks as it does on 0.23.0.
- [ ] **Step 6: Commit**: `Backfill settled flights' tracks from their logs at startup (D-301)`.

### Task 5: Flights reads tracks from the database

**Files:**
- Modify: `src/flight_list_model.h/.cpp`, `src/airline_queries.h/.cpp` (`FlightView` gains
  `std::optional<double> distanceNm, maxAltFt` from a `LEFT JOIN flight_track`)
- Modify: `src/review_writer.cpp` (drop the stale `flight_history.h` include)
- Delete: `src/flight_history.h`, `src/flight_history.cpp`, `tests/flight_history_test.cpp` (CMake lists too)
- Modify: `qml/FlightsPage.qml`, `qml/YourFlightPage.qml` only if `loading` or a removed property is referenced
  (the report says not)
- Test: `tests/qt_models_test.cpp`

**Interfaces:**
- Consumes: Task 3's `readFlightTrack`.
- Produces: `FlightListModel` with no worker thread: `reload()` reads the rows and emits `tracksChanged()` itself;
  `track(row)` and `trackRuns(row)` call `readFlightTrack(db_, logFlightId)` for that row (no cache);
  `DistanceNmRole`/`MaxAltFtRole` read `FlightView`'s new fields (-1 when absent, as today); `summary(row)` takes the
  distance from `FlightView`. `reloadBlocking()` and `loading` go.

- [ ] **Step 1: Rewrite the Qt tests first**: `FlightListRowsFromDatabaseAndTrackFromLog` →
  `FlightListTrackFromTheDatabase` (a settled flight with a written track → `track(0)` has its points, `distanceNm`
  role in nm); `FlightListWithoutALogTrackShowsTheTwoAirports` → `FlightListWithoutATrackShowsTheTwoAirports` (no
  row → two airport points, `DistanceNm < 0`); delete `FlightListReloadReadsRowsAtOnceAndTracksOnAWorker` and
  `DestroyingTheFlightListWhileLoadingDoesNotWait`; keep `FlightListLeavesOutInterruptedFlights` and `TrackRunsByBand`
  working from database tracks. Port any `FlightHistory` test whose behaviour still exists into
  `flight_track_test.cpp` (most already are, from Task 1).
- [ ] **Step 2: Run them to see them fail** (`ctest --preset x64-debug -R FlightList`).
- [ ] **Step 3: Implement** the model change and delete `flight_history.*`.
- [ ] **Step 4: Run** the whole suite on both presets; qmllint.
- [ ] **Step 5: Grab** Flights (`--grab --page 1`) and Your Flight's summary if one is showing, from the release
  build → the map draws as before.
- [ ] **Step 6: Commit**: `Flights reads tracks from the database; the log reader goes (D-301, supersedes D-060/D-111's
  tracks)`.

## Part B — one LiveFlight

### Task 6: `blocktime::LiveFlight`

**Files:**
- Create: `src/live_flight.h`, `src/live_flight.cpp` (`blocktime-core`)
- Test: `tests/live_flight_test.cpp` (`blocktime-tests`)
- Modify: `tests/qt_models_test.cpp` (rename the `LiveFlight` fixture to `YourFlightRig`)

**Interfaces:**
- Consumes: `PlannedFlightView` (`planned_flight.h`), `RouteProgress` (`route_progress.h`), `PlanTimeline`,
  `TaxiTimes`, `FlightNow`, `Predictions`, `predict` (`predictions.h`), `PreFlightLog` (`preflight_log.h`),
  `TelemetrySample`, `BlockEvent`.
- Produces:
  ```cpp
  class LiveFlight {
  public:
      // A different flight (the header's key: origin, destination, number, plannedAt, plan request id, route size)
      // starts over and returns true. nullopt keeps the flight held (settling, the summary). settledBefore marks a
      // summary read from the database at startup.
      bool setFlight(std::optional<PlannedFlightView> view, bool settledBefore = false);
      void onSample(const TelemetrySample& s, TimePoint at);   // route progress, fuel, sample time
      void onBlockEvent(const BlockEvent& e);                    // block out / in times, parking at block in
      void onEvent(std::string_view type, const nlohmann::json& data);  // phase_changed, liftoff, touchdown, and the
                                                                        // pre-flight log's events
      const std::optional<PlannedFlightView>& flight() const;
      bool settledBefore() const;
      const std::string& phase() const;           // the last phase_changed code; "" before block out
      bool airborne() const;
      std::optional<TimePoint> blockOut() const, liftoff() const, touchdown() const, blockIn() const;
      const std::string& blockInParking() const;
      const RouteProgress& progress() const;
      const PlanTimeline& timeline() const;
      const PreFlightLog& preflight() const;
      std::optional<TimePoint> sampleAt() const;
      Predictions predictions(TimePoint now) const;  // what DashboardHeader::predictions() computes today
  };
  ```
  Exact rules are today's: take them from `DashboardHeader` (key cpp:36-40, rebuild on a new key cpp:61-109,
  liftoff/touchdown cpp:162-173, `predictions()` cpp:232-243) and `PreFlightModel` (`log_.setFlight(origin,
  plannedAt)`, the events it forwards). Where the header and the in-flight model disagree today (the in-flight
  model's "new flight" compares only `plannedAt` and origin; its phase starts at `"at_gate"`), the header's rule wins
  and Task 8 maps the in-flight model's display words from `LiveFlight` — a ledgered ruling if a test shows a change.

- [ ] **Step 1: Write the failing tests**:
  - `LiveFlight.SameFlightKeepsState` (set twice → second returns false; progress kept after a sample).
  - `LiveFlight.DifferentFlightStartsOver` (a new plan request id → true; phase, liftoff, touchdown, block times and
    the pre-flight log reset).
  - `LiveFlight.NoViewKeepsTheHeldFlight`.
  - `LiveFlight.EventsSetTheTimes` (liftoff → airborne and its time; touchdown → time; a liftoff after a touchdown
    clears the touchdown; `phase_changed` → `phase()`).
  - `LiveFlight.BlockEventsSetTimesAndParking`.
  - `LiveFlight.PredictionsAreWhatPredictGives` (same inputs through `predict(timeline, taxi, FlightNow{...})` by
    hand → equal fields).
  - `LiveFlight.PreFlightLogIsFed` (an `atc_exchange` clearance line → `preflight().clearedAt()` set).
- [ ] **Step 2: Run them to see them fail.**
- [ ] **Step 3: Implement**, and rename the Qt fixture.
- [ ] **Step 4: Run** `-R LiveFlight` → pass; the whole suite.
- [ ] **Step 5: Commit**: `LiveFlight: one copy of the flight on show, in plain C++ (review 3.3, D-301)`.

### Task 7: the bridge owns and feeds it

**Files:**
- Modify: `src/recorder_bridge.h/.cpp`, `src/flight_source.h` (and `.cpp` if it has one), `src/your_flight_model.cpp`,
  `src/replay_planned_flight.cpp` (only for the base constructor's new argument)
- Test: `tests/qt_models_test.cpp`

**Interfaces:**
- Consumes: Task 6's `LiveFlight`.
- Produces:
  - `RecorderBridge`: `const blocktime::LiveFlight& live() const;`
    `void setPlannedFlight(std::optional<blocktime::PlannedFlightView> view, const QString& summaryFlightId);`
    `using SettledLookup = std::function<std::optional<blocktime::PlannedFlightView>(const QString&)>;`
    `void setSettledLookup(SettledLookup lookup);` and a new signal `liveFlightChanged()`, emitted by
    `setPlannedFlight` when the flight changed. `applySample`, `applyBlockEvent` and `applyFlightEvent` feed
    `live_` before anything else they do.
  - `FlightSource(RecorderBridge& bridge, QObject* parent)`: the base constructor connects
    `changed` → `bridge.setPlannedFlight(view(), summaryFlightId())` (a direct connection made first, so it runs
    first). The no-view-but-summary rule from `refreshFlight` (ask the settled lookup, mark `settledBefore`) moves
    into `setPlannedFlight`.

- [ ] **Step 1: Write the failing tests**:
  - `RecorderBridge.LiveFlightIsCurrentWhenSignalsFire` (a slot on `sampleChanged` reads `live().sampleAt()` and
    `progress().flownNm()` → already the new sample's; same for `blockEvent` → `live().blockOut()`, and
    `flightEvent("liftoff")` → `live().airborne()`).
  - `FlightSource.TheBridgeHearsFirst` (a slot connected to a `FlightSource`'s `changed` after construction reads
    `bridge.live().flight()` → already the new view).
  - `RecorderBridge.SummaryAtStartupFromTheLookup` (no view, a summary id, a lookup → `live().flight()` is the
    looked-up view and `settledBefore()`).
- [ ] **Step 2: Run them to see them fail.**
- [ ] **Step 3: Implement.** `app_main.cpp` calls `bridge.setSettledLookup(...)` with what it now passes as the
  header's `SettledFlight`; `ReplaySession::makeBridge()` sets a lookup that returns its `view_`.
- [ ] **Step 4: Run** the Qt suite → all pass (models unchanged so far).
- [ ] **Step 5: Commit**: `The bridge feeds LiveFlight before it signals (review 3.3)`.

### Task 8: the models read it

**Files:**
- Modify: `src/dashboard_header.h/.cpp`, `src/preflight_model.h/.cpp`, `src/inflight_model.h/.cpp`,
  `src/app_main.cpp`, `src/replay_session.cpp`
- Test: `tests/qt_models_test.cpp`
- Modify: `docs/dashboard.md` (only where it describes which model holds what)

**Interfaces:**
- Consumes: `bridge.live()`, `liveFlightChanged()`.
- Produces: new constructors
  - `DashboardHeader(RecorderBridge& bridge, FlightSource& planned, QString airlineIcao, QString airlineName,
    QObject* parent = nullptr)` (no `SettledFlight`; that lookup now lives on the bridge);
  - `InFlightModel(RecorderBridge& bridge, FlightSource& planned, int vipAttendantsTimes, QObject* parent = nullptr)`
    (no `const DashboardHeader*`); `PreFlightModel` unchanged.
  - Removed state: the header's `flight_`, `flightKey_`, `settledBefore_`, `progress_`, `timeline_`, `phase_`,
    `airborne_`, `liftoff_`, `touchdown_`, `blockIn_`, `sampleAt_`, `parking_`; the in-flight model's `flight_`,
    `hasFlight_`, `log_`, `phase_` (derived from `live().phase()` and `blockOut()`), `touchedDown_`; the pre-flight
    model's `log_`, `flight_`, `hasFlight_`. Display-only state (the header's arc and marks, the in-flight model's
    lamps, ATC card, cockpit and ATIS JSON) stays where it is. `DashboardHeader::predictions()` returns
    `bridge_.live().predictions(bridge_.now())`.

- [ ] **Step 1: Write the failing test** `InFlightModel.OrderOfConstructionDoesNotMatter`: two rigs fed the same
  replay view and samples, one building the header first and one the in-flight model first → equal speed bug,
  plan-fuel bug and prediction readouts after each sample. Update every test that passes a header to `InFlightModel`
  or a `SettledFlight` to `DashboardHeader` (`SpeedBug`, `PlanFuelBug`, `PredictionReadoutsFollowTheHeader` —
  renamed `PredictionReadoutsFollowTheFlight`, `HeaderRig`, `StagesDriveThePanels`, `SettlingDisplay`).
- [ ] **Step 2: Run it to see it fail** (it doesn't compile against the old constructors).
- [ ] **Step 3: Implement**, model by model, running the Qt suite after each.
- [ ] **Step 4: Run** both suites on both presets; qmllint; `BlockTime.exe --demo` in the debug build and
  `--grab --page 0` with a demo flight → the Live page reads as before.
- [ ] **Step 5: Commit**: `The Live models read LiveFlight; no model reads another (review 3.3)`.

## Part C — the recorder split

### Task 9: `EventSink` and the observer in core

**Files:**
- Create: `src/recorder_observer.h` (`RecorderObserver`, `ConnectionState`, moved from `recorder.h`),
  `src/event_sink.h`, `src/event_sink.cpp` (`blocktime-core`)
- Modify: `src/recorder.h`, `src/recorder.cpp`, `src/recorder_bridge.h` (includes)
- Test: `tests/event_sink_test.cpp`

**Interfaces:**
- Produces:
  ```cpp
  class EventSink {
  public:
      using WriteFn = std::function<bool(std::string_view type, const nlohmann::json& data)>;
      EventSink(WriteFn write, RecorderObserver& observer);
      void history(const std::string& type, const nlohmann::json& data);  // through the outbox (D-227); not told
      void record(std::string_view type, const nlohmann::json& data);     // written once; a failure is dropped
      void flightEvent(const LogEvent& e);       // history, then onFlightEvent, then the feed line (writeFlightEvents)
      void blockEvent(const BlockEvent& e);      // logBlockEvent as today: outbox, WARNING if held, feed, observer
      void retry(TimePoint now);                 // HeldEventRetry: flush at most every 5 s, and the held report
      void finish();                             // flush; LOST: lines for what's still held
      RecorderObserver& observer();
  };
  ```

- [ ] **Step 1: Write the failing tests** with a fake `WriteFn` that fails on demand and a recording observer:
  `EventSink.FlightEventWrittenThenTold` (order: write, `onFlightEvent`, `onLine`); `EventSink.HeldEventIsStillTold`
  (today's behaviour, pinned); `EventSink.BlockEventHeldWarns`; `EventSink.RetryWaitsFiveSeconds`;
  `EventSink.HeldReportedOnceWhileHeld` (`onProblem` once when held, `""` once when flushed);
  `EventSink.FinishPrintsLostLines` (`"LOST: block_out {...}"`, error flag set); `EventSink.RecordIsNotHeld`.
- [ ] **Step 2: Run them to see them fail.**
- [ ] **Step 3: Implement**, and make `Recorder::run` use one `EventSink` for `logHistory`, `logBlockEvent`,
  `writeFlightEvents`, `HeldEventRetry` and the exit's `LOST:` lines. Nothing else changes in `run()` yet.
- [ ] **Step 4: Run** both suites on both presets.
- [ ] **Step 5: Commit**: `EventSink: the recorder's durability rules in one tested place (review 3.5, D-227)`.

### Task 10: `FlightSession`

**Files:**
- Create: `src/flight_session.h`, `src/flight_session.cpp` (`blocktime-core`; `TelemetryLogger`, `toPhaseSample`
  and `flightLine` move here from `recorder.cpp`)
- Modify: `src/recorder.cpp` (`run()` keeps the start retry, `EventLog`, `EventSink`, `SimConnection`, the loop,
  connection handling and the airport requests; each callback is one call into the session)
- Test: `tests/flight_session_test.cpp`
- Modify: `docs/recorder.md` (a short "Inside the recorder" section: `Recorder` / `FlightSession` / `EventSink`, and
  the ordering rules below)

**Interfaces:**
- Consumes: Task 9's `EventSink`; `FlightTargetSlot`, `AppEvent`, the detector/tracker/monitor types and
  `SimConnection`'s record types (`FastSample`, `AltimeterSample`, `AirportFacilities`, `GsxValues`, `PmdgCockpit`,
  `AirportRunways`).
- Produces:
  ```cpp
  struct SimContext { std::string aircraftPath; bool paused = false; double activeSeconds = 0; };
  class FlightSession {
  public:
      FlightSession(EventSink& sink, const FlightTargetSlot& target);
      void recoverCrash(const std::filesystem::path& eventsDir);  // recorder_crash for an open flight (D-048)
      // The detector's event, if any, after it was handled (the recorder uses it for --probe).
      std::optional<BlockEvent> onSample(const TelemetrySample& s, bool simRunning, const SimContext& sim,
                                         TimePoint now);
      void onFastSample(const FastSample& f);
      void onAltimeter(const AltimeterSample& a);
      void onAirport(AirportFacilities a);
      void onThresholds(AirportRunways r);
      void onGsx(const GsxValues& v, TimePoint now);
      void onCockpit(const PmdgCockpit& c);
      void onSiSeatbelt(double value);
      void onSimState(bool running);
      void onSessionEnded(std::string_view reason);      // endSession
      void onSimOpened();                                // telemetry, cockpit and panel reset
      void onAppEvent(const AppEvent& e, bool atExit);    // atExit: logged only, as today
      void tick(TimePoint now, bool paused);              // writeCockpit, writePanel, sink.retry
      bool wantsFastSampling() const;
  };
  ```
  The parameter types follow `sim_connection.h`'s callback aliases exactly; adjust a by-value/by-reference choice to
  match them.

- [ ] **Step 1: Write the failing ordering tests** (fake write recording `(type, data)`, recording observer, a
  `FlightTargetSlot` with a matching target; samples built like `block_detector_test.cpp`'s):
  - `FlightSession.BlockOutOrder`: an unaccepted target → written types `flight_accepted` (`at_block_out: true`),
    `block_out`, `phase_changed` (pushback), `cockpit`; the observer hears `block_out` after it was written.
  - `FlightSession.BlockInOrder`: written `block_in`, then `phase_changed` (arrived) — today's order, pinned.
  - `FlightSession.RecorderCrashFirst`: an events dir with an open flight → `flight_interrupted` with reason
    `recorder_crash` before anything else.
  - `FlightSession.FastSamplingFollowsTheTracker`: `wantsFastSampling()` matches `FlightTracker::wantsFastSampling()`
    after block out, after a sample on final, after block in.
  - `FlightSession.AppEventLoggedThenTold`, `FlightSession.AcceptedWritesSnapshotAndTelemetry`,
    `FlightSession.AppEventsAtExitAreOnlyLogged`.
  - `FlightSession.InvalidSampleTellsTheDetector` (an invalid sample → `telemetry_invalid` once, no block event).
- [ ] **Step 2: Run them to see them fail.**
- [ ] **Step 3: Implement** by moving `run()`'s lambdas into the session's methods unchanged in order. The `simPtr`
  cycle goes: the sample's sim context is passed in, and the recorder calls `sim.setFastSampling(
  session.wantsFastSampling())` after each `pump()` and in the fast-sample callback.
- [ ] **Step 4: Run** both suites on both presets.
- [ ] **Step 5: Commit**: `FlightSession: the recorder's wiring in testable plain C++ (review 3.5)`.

### Task 11: re-record a log

**Files:**
- Test: `tests/flight_session_test.cpp`

**Interfaces:**
- Consumes: Task 10's `FlightSession`; `telemetryFromJson` (`telemetry_json.h`), `loadFlightEvents`
  (`flight_events.h`), `kKbfiKpdxDir` / `kKsanKsjcDir` (`log_fixture.h`).

- [ ] **Step 1: Write the test** `FlightSessionReRecord.KbfiKpdx` (and the same for ksan-ksjc): read the fixture's
  lines; build the target from its `block_out` line (`simFolder` = `aircraft_folder`, origin = its lat/lon, fuel on
  record 0, `accepted = true`); feed each `telemetry` line in order through `onSample(telemetryFromJson(data), true,
  SimContext{path whose folder is aircraft_folder, false, seconds since the first line}, ts)`. Assert:
  - one `block_out` and one `block_in` written; their times within 10 s of the logged ones (the fixtures keep every
    line near the block events);
  - the `phase_changed` codes written equal the logged ones in order, each within 60 s of the logged time (the
    fixtures keep one telemetry line in five away from events);
  - `distance_m` of `readFlownTrack` over the re-recorded lines within 1 % of the logged one's.
- [ ] **Step 2: Run it.** If it passes at once, that is the point of this test (the refactor kept behaviour); record
  that in the ledger. If a tolerance is wrong because of the fixture's thinning, widen it with a ledgered ruling
  that names the cause; if a phase differs, that is a finding: debug it (`systematic-debugging`).
- [ ] **Step 3: Commit**: `Re-record two logs through FlightSession (review 3.5)`.

### Task 12: docs, version, review, release

**Files:**
- Modify: `CMakeLists.txt` (0.24.0), `docs/roadmap.md` (step 7 done), `docs/progress.md`, `docs/decisions.md`
  (D-301 status after Dave's answer; D-060 and D-111 noted "tracks superseded by D-301"), `docs/README.md` if a new
  note was written, `docs/recorder.md`, `docs/database.md`, `README.md` only if a build step changed.

- [ ] **Step 1:** update the docs and version.
- [ ] **Step 2:** `requesting-code-review` on the whole range (fresh reviewer, most capable model), then
  `receiving-code-review`.
- [ ] **Step 3:** both presets build with no warnings, both suites pass, qmllint clean; release grabs of Flights and
  Fleet.
- [ ] **Step 4:** commit, push `main` (D-121).
