# Milestone 22 — The Flight Board Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** a Flight Board screen after Journeys in the sidebar: a map of every rotation ship, then three split-flap
boards (Now, one row per ship; Later today; Earlier today, folded). Rows flip when they change, never while Dave
records.

**Architecture:** one plain C++ read in `blocktime-core`, `flightBoard(db, …, now)`. It reads the rotation tables
written by milestone 21's engine plus the journey flights' facts (`rotationFacts`) and returns every row and every
plane for a moment. The read is pure apart from the database and writes nothing. Each status comes from the stored
timeline and the clock. Small pure helpers sit beside it: the estimates chain (`board_estimates`) and the position
along a path (`board_map`). A Qt model, `FlightBoardModel`, refreshes it once a minute and after each engine advance,
on the UI thread with the app's own connection. It holds three keyed list models, so a changed row keeps its delegate
and flips. QML only displays: `FlightBoardPage`, `BoardRow` (per-cell flips) and `FleetMap` (planes on the dark
tiles).

**Tech Stack:** C++20 (MSVC), SQLite through the sqlite3 C API, `std::chrono` time zones, GoogleTest, Qt 6 / QML
(Basic style, Qt Location for the map).

**Spec:** `docs/rotations.md` "Screens → The Flight Board" and "Milestones" item 2; the approved mockup
`docs/mockups/m21-flight-board.html` (v4); D-144 (greyed entry, rows flip only on change and not while recording),
D-264 (AM/PM), D-248 (1920×1080), D-054 (Theme), D-338/D-339 for milestone 21's tables.

## Findings and Claude's calls (D-340, Proposed)

The design and the mockup fix the look, the columns and the statuses. These calls fill the gaps. Each one goes in
D-340 for Dave to confirm.

1. **Rotation ships only in 22.** Journey ships ("YOUR LEG", violet) are milestone 25's ("journey legs on the board").
   Until a rotation has a ship the sidebar entry is greyed. Milestone 25 widens that to "no rotations and no journeys".
2. **A row's click opens the rotation's page** (the complete journey's page) until milestone 23 builds the live view.
   Clicking a plane does the same.
3. **Where a plane is on the map:** the board's map doesn't use the recording (that's 23's live view, which replays
   it). An airborne ship sits along the journey flight's stored track (`flight_track_point`) at the share of the
   track's distance equal to its share of the leg's airborne time (takeoff to landing, from `background_leg`). During
   taxi it sits at the airport. With no stored track it follows the great circle. It points along the path. A ship at
   the gate points towards its next destination (its last leg's destination when its day is done).
4. **Ground statuses from the measured services** (the next leg's `LegMeasurement`):
   - **DEBOARDING** from the ship's block in for `deboardingBefore` minutes.
   - **BOARDING** from the estimated departure minus `boarding` minutes until block out.
   - **AT GATE** between the two.
   - **PUSHBACK** from block out until the `taxi_out` phase.
   A connecting leg has no deboarding or boarding, so it reads AT GATE throughout.
5. **Air statuses** come from the leg's stored `background_leg_phase` rows:
   - pushback → PUSHBACK; taxi_out → TAXI OUT; takeoff and climb → CLIMB FL350; cruise → CRUISE FL350;
   - descent → DESCENT; approach and go_around → APPROACH; landing → LANDED; taxi_in → TAXI IN.
   The level is the journey flight's planned cruise (`flight_plan.cruise_altitude_ft`, "FL350", or "9,000 FT" below
   18,000 ft). With no plan it's just CLIMB or CRUISE. HOLDING, DELAYED, CANCELLED and DIVERTED come with milestone 24.
6. **Two statuses the mockup didn't need:**
   - **PAUSED** for a paused ship that has parked: FROM is where it is, nothing else.
   - **NIGHT STOP** for a ship whose day has no legs left (after its last leg, before the next 5:30 AM dispatch):
     FROM is where it is, GATE where it parked.
7. **Estimates** (`estimateLegs`):
   - A leg in the air is expected at its stored `block_in_at`. The engine already rolled it, so the board shows what
     will happen.
   - Each leg still to fly departs at the later of its scheduled departure and the previous leg's estimated arrival
     plus the next leg's measured ground time (`groundBeforeS`). It arrives that departure plus its scheduled block.
   - The first leg after a night departs on schedule.
   - **Late** (amber) means more than `on_time_min` (15) after schedule. In milestone 21 the only delays are the small
     variation, so amber will be rare until 24.
8. **"Today" is each ship's own day:** its latest `ship_day`. Earlier today lists that day's settled legs. Later today
   lists its undeparted legs, except the one on Now. At each ship's 5:30 AM dispatch its Earlier rows go.
9. **Order:** Now by ship number; Later today and Earlier today by scheduled departure, then ship number.
10. **GATE text** is the last word of the parking name ("Gate F5" → "F5", "Spot 17" → "17"), in **4** tiles, not the
    mockup's 3, so "D14A" fits. With no gate it's blank.
11. **Flips:** a board's rows are diffed by key. Now is keyed by ship; Later and Earlier by scheduled leg. When the
    keys are the same and in the same order, each changed row updates in place and only its changed cells flip. When
    rows come or go (a leg departs from Later), that board is rebuilt without flipping. The first fill never flips.
    While recording (`recordingOpen`) the model doesn't refresh at all, so nothing flips.
12. **Refresh:** a 60 s timer on the UI thread, plus the worker's `advanced` signal. The map's planes move once a
    minute; no continuous animation. Map items jump to their new positions (no glide).
13. **The map** fits the rotation airports once when the screen first fills, plus a margin, and draws them as small
    labelled dots. With no CARTO key there are no tiles: a plain dark panel with the same planes, positioned
    equirectangularly in the airports' box (as RouteMap's plain view). The tile plugin moves into a shared
    `DarkTiles.qml`, used by RouteMap too.
14. **Clock** at the top right: "Fri 4 Dec · 2:12 PM", in Dave's display zone.
15. **The flight number** reads "CCR 1306": the airline's ICAO code from `airline.yaml`, a space, then the leg's flight
    number.
16. **Version 0.32.0.** `--page` indices move: the Flight Board is `--page 4` and Money `--page 5` (README).

## Global Constraints

- Columns (mockup v4), tiles per column: SHIP 2, FLIGHT 8, FROM 4, TO 4, GATE 4, DEP 8, ARR 8, STATUS 12, EXPECTED 8,
  then the rotation's name and layout as plain text with the `Theme.rotation` left border.
- Board headers: Now "STATUS / EXPECTED", Later today "REMARKS / EXP DEP", Earlier today "STATUS / ARRIVED".
  Titles: "NOW · 6 ships", "LATER TODAY · 11 legs", "EARLIER TODAY · 10 legs flown · 9 on time" (folded by default).
- Later today REMARKS: ON TIME or DELAYED. Earlier today STATUS: ARRIVED or ARRIVED LATE. No cancellations ahead of
  time.
- Times in Dave's local time as "1:05 PM" (`localClock`, D-264). DEP and ARR are the frozen schedule, dimmed. EXPECTED
  is green on time and amber late. Late means more than 15 min (`RotationConfig::onTimeMin`).
- Map: rotation ships in `Theme.rotation`. In the air, a filled plane with the label "CCR 1306 · CRUISE FL350". At the
  gate, an outlined plane, labelled on hover "Ship 10 · CCR 1308 KOAK→KPDX". Hovering a plane lights its rows and the
  other way round (`#3A424D`, a new `Theme.boardRowHot`).
- **Nothing is written.** The board is a read of milestone 21's tables (D-331's facts stay untouched). Background legs
  never appear in Flights.
- Display only (CLAUDE.md): no logic in QML beyond layout, hover and the flip animation. Under 1% CPU: timers run only
  while a cell flips. Every new QML file has the GPL header, `import BlockTime`, `pragma ComponentBehavior: Bound`, and
  `required` properties in delegates. qmllint is clean.
- Designed for a maximized 1920×1080 window (D-248). The page scrolls when the boards outgrow it.

## Review Focus

1. **A journey flight with no stored track or no flight plan** (older flights, or the test fixture). The plane follows
   the great circle and the status reads "CLIMB"/"CRUISE" with no level. Tests:
   `BoardMap.GreatCircleWhenNoTrack` (Task 2) and `FlightBoard.NoPlanNoLevel` (Task 1).
2. **A ship with nothing left today** (evening after its last leg, or assigned during the curfew). Now reads NIGHT
   STOP, and Later today shows nothing of tomorrow. Test: `FlightBoard.NightStopAfterLastLeg` (Task 1).
3. **A paused ship.** In the air it keeps its leg's air status. Once parked it reads PAUSED, and its dropped legs leave
   Later today. Test: `FlightBoard.PausedShipParked` (Task 1).
4. **Lateness carried down the day.** A late arrival pushes every later leg's EXP DEP through the measured ground
   time, and the slack absorbs part of it. Test: `BoardEstimates.LateInboundCarriesThroughSlack` (Task 1).
5. **No rotations at all** (Dave's airline before he assigns a ship): the entry is greyed, the boards are empty, and
   nothing crashes on an empty airport list for the map fit. Tests: `FlightBoard.EmptyAirline` (Task 1) and
   `FlightBoardModel.UnavailableWhenNoShips` (Task 3).

---

### Task 1: The board's rows (`flight_board`, `board_estimates`)

**Files:**
- Create: `src/board_estimates.h`, `src/board_estimates.cpp`, `src/flight_board.h`, `src/flight_board.cpp`
- Modify: `CMakeLists.txt` (both sources to `blocktime-core`; both tests to `blocktime-tests`)
- Test: `tests/board_estimates_test.cpp`, `tests/flight_board_test.cpp` (on `RotationFixture`; the engine run as in
  `rotation_engine_test.cpp`'s `advance`)

**Interfaces:**
- Consumes: `rotationFacts`, `RotationLeg` (`measured.deboardingBefore/boarding`, `groundBeforeS`, `originParking`,
  `arrivalParking`, `measured.flightId`); `loadRotation`; `localClock`; `RotationConfig::onTimeMin`.
- Produces:

```cpp
// board_estimates.h
struct EstimateIn  { std::chrono::sys_seconds scheduledOut, scheduledIn; int groundBeforeS = 0; };
struct EstimateOut { std::chrono::sys_seconds out, in; };
// `freeAt`: the known or estimated block in before the first leg; nullopt after a night (departs on schedule).
std::vector<EstimateOut> estimateLegs(std::optional<std::chrono::sys_seconds> freeAt, const std::vector<EstimateIn>& legs);

// flight_board.h
enum class BoardTone { Plain, OnTime, Late, Dim };
struct BoardRow {
    std::string key;                    // Now: "ship:<airplaneId>"; Later/Earlier: "leg:<scheduledLegId>"
    std::int64_t airplaneId = 0, journeyId = 0;
    std::array<std::string, 9> cells;   // SHIP FLIGHT FROM TO GATE DEP ARR STATUS TIME, unpadded
    BoardTone statusTone = BoardTone::Plain, timeTone = BoardTone::Plain;
    std::string rotation, layout;       // "West Coast Hops - Reverse", "737-800 Economy"
};
struct BoardPlane {
    std::int64_t airplaneId = 0, journeyId = 0;
    double lat = 0, lon = 0, headingDeg = 0;
    bool airborne = false;
    std::string label;                  // in the air "CCR 1306 · CRUISE FL350", at the gate "Ship 10 · CCR 1308 KOAK→KPDX"
};
struct BoardAirport { std::string icao; double lat = 0, lon = 0; };
struct FlightBoard {
    std::vector<BoardRow> now, later, earlier;
    int earlierOnTime = 0;
    std::vector<BoardPlane> planes;     // filled by Task 2
    std::vector<BoardAirport> airports; // every airport of a rotation with ships, by ICAO
};
FlightBoard flightBoard(db::Database& db, const Catalog& catalog, std::string_view airlineIcao,
                        std::chrono::sys_seconds now, int onTimeMin,
                        const std::chrono::time_zone* zone = displayZone());
```

- [ ] **Step 1: Write the failing estimate tests** (`board_estimates_test.cpp`; times as `at("…Z")`)
  - `BoardEstimates.OnScheduleStaysOnSchedule`: freeAt 10:00, legs (10:50→12:35, ground 40 min) and (13:15→15:00,
    ground 40 min). Expect outs 10:50 and 13:15, ins 12:35 and 15:00.
  - `BoardEstimates.LateInboundCarriesThroughSlack`: freeAt 10:30 with the same legs. Expect leg 1 out 11:10, in
    12:55. Leg 2 out 13:35 (12:55 + 40), in 15:20.
  - `BoardEstimates.AfterANightOnSchedule`: freeAt nullopt; the first out equals its scheduled out.
- [ ] **Step 2: Run them to see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R BoardEstimates`
  Expected: build fails, `estimateLegs` undeclared.
- [ ] **Step 3: Implement `estimateLegs`** in `board_estimates.cpp`. Each out is the later of the scheduled out and
  freeAt + ground; each in is out + (scheduledIn − scheduledOut); freeAt becomes that in.
- [ ] **Step 4: Run them to see them pass** (same command, 3 tests pass).
- [ ] **Step 5: Write the failing board tests** (`flight_board_test.cpp`, `RotationFixture`; zone
  `America/Denver`; ICAO "CCR"). Assign Ship 3 at `2026-12-04T10:00:00Z`, advance the engine to the instant under
  test, then call `flightBoard`. Read the instants the test needs from the database (the first `background_leg`'s
  `block_out_at`, `takeoff_at`, `block_in_at`; `background_leg_phase`), not hard-coded. Add a `flight_plan` row with
  `cruise_altitude_ft` 35000 for the journey flight of each leg, except in `NoPlanNoLevel`.
  - `FlightBoard.EmptyAirline`: before any assign, every list is empty, `airports` too.
  - `FlightBoard.PushbackFirstLeg`: the day is dispatched at 12:30Z and, as the ship was idle all night, its first leg
    blocks out at once. At that leg's `block_out_at` + 30 s, Now has one row: `cells` = {"3", "CCR 1300", "KSLC",
    "KPHX", <its arrival gate>, <localClock of scheduled out>, <… in>, "PUSHBACK", <localClock(block_in_at)>},
    `timeTone` OnTime, rotation "West Coast Hops", layout "737-800 Premium". Later today has the day's other legs
    (5 rows), ordered by DEP. Earlier is empty.
  - `FlightBoard.BoardingWindow`: first assert that leg 1 arrived within its slack, so leg 2's estimate is its
    schedule. Then, at leg 2's scheduled out − its boarding minutes + 1 min: STATUS "BOARDING", FROM "KPHX", and
    Later today has 4 rows.
  - `FlightBoard.AirStatusesFollowPhases`: at takeoff + 1 min "CLIMB FL350"; at the cruise phase's start + 1 min
    "CRUISE FL350"; at the descent phase + 1 min "DESCENT"; at the taxi_in phase + 1 min "TAXI IN". In the air TIME is
    `localClock(block_in_at)` and GATE comes from `arrivalParking`.
  - `FlightBoard.DeboardingThenAtGate`: at the first block in + 1 min, STATUS "DEBOARDING" and FROM "KPHX" (the next
    leg). After the deboarding minutes, "AT GATE". Earlier now has one row with STATUS "ARRIVED" and TIME
    `localClock(block_in_at)`, `earlierOnTime` 1.
  - `FlightBoard.NoPlanNoLevel`: with no `flight_plan` rows, at takeoff + 1 min, STATUS "CLIMB".
  - `FlightBoard.NightStopAfterLastLeg`: at `2026-12-05T08:00:00Z` (1 AM Denver; the day's legs are done), Now reads
    {"3", "", "KOAK", "", <gate parked>, "", "", "NIGHT STOP", ""}. Later is empty; Earlier has 6 rows.
  - `FlightBoard.PausedShipParked`: pause Ship 3 while its first leg is in the air, then advance past that leg's block
    in. Now reads STATUS "PAUSED", FROM "KPHX". Later today is empty.
  - `FlightBoard.LateArrivalIsAmber`: advance past the first block in, then set that leg's `block_in_at` to its
    scheduled in + 20 min (a test-only UPDATE; no trigger forbids it). Call `flightBoard` 1 min after it, without
    advancing again. Earlier reads STATUS "ARRIVED LATE" with `statusTone` and `timeTone` Late, `earlierOnTime` is 0,
    and Now's TIME (leg 2's estimated departure) is Late only if the 20 min outruns the slack. Assert whichever
    `estimateLegs` gives.
- [ ] **Step 6: Run them to see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R FlightBoard`
  Expected: build fails, `flightBoard` undeclared.
- [ ] **Step 7: Implement `flightBoard`** in `flight_board.cpp`:
  - For each rotation ship (`rotation_ship` joined to its latest `ship_day`), read the day's `scheduled_leg`s with any
    `background_leg` and settlement. Its `RotationFacts` are cached per journey within the call.
  - The ship's moment: in the air when the latest departed leg is unsettled and `now < block_in_at`; otherwise at the
    gate.
  - Statuses per calls 4–6, estimates per call 7 through `estimateLegs`, gate text per call 10. The cruise level comes
    from `flight_plan` of the leg's journey flight (`measured.flightId`).
  - A Now row's DEP and ARR are its current or next leg's schedule.
- [ ] **Step 8: Run them to see them pass**

  Run: `ctest --preset x64-debug -R "FlightBoard|BoardEstimates"`
  Expected: all pass.
- [ ] **Step 9: Commit**

  ```powershell
  git add src/board_estimates.* src/flight_board.* tests/board_estimates_test.cpp tests/flight_board_test.cpp CMakeLists.txt
  git commit -m "The Flight Board's rows: statuses from the stored timeline, estimates down the day (D-340)"
  ```

### Task 2: Planes on the map (`board_map`)

**Files:**
- Create: `src/board_map.h`, `src/board_map.cpp`
- Modify: `src/flight_board.cpp` (fills `planes` and `airports`), `CMakeLists.txt`
- Test: `tests/board_map_test.cpp`, `tests/flight_board_test.cpp`

**Interfaces:**
- Consumes: `LatLon`, `distanceMeters`, `initialCourseDeg`, `greatCirclePoints` (`geo.h`); Task 1's `BoardPlane`,
  `BoardAirport`.
- Produces:

```cpp
// board_map.h
struct PathPoint { LatLon at; double headingDeg = 0; };
// The point at `share` (0..1, clamped) of the path's length, heading along the path there. Needs ≥ 2 points.
PathPoint pointAlong(const std::vector<LatLon>& path, double share);
// The journey flight's stored track (flight_track_point by seq), or a 64-segment great circle between the airports
// when it has none.
std::vector<LatLon> legPath(db::Database& db, std::int64_t journeyFlightId, LatLon origin, LatLon destination);
```

- [ ] **Step 1: Write the failing tests**
  - `BoardMap.HalfwayAlongAStraightPath`: path (0,0)→(0,10). `pointAlong(path, 0.5)` gives lat 0 and lon 5 within
    1e-6, heading 90 within 0.5°.
  - `BoardMap.ShareByDistanceNotPoints`: path (0,0)→(0,1)→(0,10). Share 0.5 gives lon 5 (not the middle point).
  - `BoardMap.ClampsShare`: shares −0.2 and 1.4 give the first and last points.
  - `BoardMap.GreatCircleWhenNoTrack`: `legPath` for a flight id with no track gives 65 points from KSLC to KPHX.
  - `FlightBoard.PlanesInTheAirAndAtTheGate` (Task 1's fixture): at takeoff + half the airborne time, one plane with
    `airborne` true, between KSLC and KPHX (its lat between the two), label "CCR 1300 · CRUISE FL350" (or the phase at
    that instant, read from `background_leg_phase`). At the first block in + 1 min, `airborne` false at KPHX's
    coordinates, heading within 1° of `initialCourseDeg(KPHX, KOAK)`, label "Ship 3 · CCR 1301 KPHX→KOAK".
    `airports` lists KOAK, KPDX, KPHX and KSLC.
- [ ] **Step 2: Run them to see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R "BoardMap|FlightBoard.Planes"`
  Expected: build fails, `pointAlong` undeclared.
- [ ] **Step 3: Implement** `pointAlong` (cumulative `distanceMeters`, then interpolation within the segment; the
  heading is the segment's `initialCourseDeg`) and `legPath`. In `flightBoard`, add the planes per call 3:
  - Before `takeoff_at`, at the origin; after `landing_at`, at the destination.
  - Between them, `pointAlong(legPath, (now − takeoff) / (landing − takeoff))`.
  - At the gate, at the airport, heading `initialCourseDeg` towards the next leg's destination.
- [ ] **Step 4: Run them to see them pass** (same command).
- [ ] **Step 5: Commit**

  ```powershell
  git add src/board_map.* src/flight_board.cpp tests/board_map_test.cpp tests/flight_board_test.cpp CMakeLists.txt
  git commit -m "Flight Board planes along the journey flight's track (D-340)"
  ```

### Task 3: `FlightBoardModel` and the keyed boards

**Files:**
- Create: `src/flight_board_model.h`, `src/flight_board_model.cpp`
- Modify: `CMakeLists.txt` (app library), `tests/qt_models_test.cpp` (or a new `tests/flight_board_model_test.cpp` in
  `blocktime-qt-tests`)

**Interfaces:**
- Consumes: Task 1's `FlightBoard`, `BoardRow`, `BoardTone`.
- Produces:

```cpp
class BoardListModel : public QAbstractListModel {  // roles: key, airplaneId, journeyId, cells (QStringList),
    Q_OBJECT                                         // statusTone, timeTone ("", "good", "late", "dim"), rotation, layout
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    // Same keys in the same order: dataChanged for each changed row only. Otherwise a model reset.
    void setRows(std::vector<blocktime::BoardRow> rows);
};

class FlightBoardModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject* now READ now CONSTANT)
    Q_PROPERTY(QObject* later READ later CONSTANT)
    Q_PROPERTY(QObject* earlier READ earlier CONSTANT)
    Q_PROPERTY(QVariantList planes READ planes NOTIFY changed)      // {airplaneId, journeyId, lat, lon, heading, airborne, label}
    Q_PROPERTY(QVariantList airports READ airports NOTIFY changed)  // {icao, lat, lon}
    Q_PROPERTY(bool available READ available NOTIFY changed)        // a rotation has a ship
    Q_PROPERTY(QString clock READ clock NOTIFY changed)             // "Fri 4 Dec · 2:12 PM"
    Q_PROPERTY(QString nowTitle READ nowTitle NOTIFY changed)       // "6 ships"
    Q_PROPERTY(QString laterTitle READ laterTitle NOTIFY changed)   // "11 legs"
    Q_PROPERTY(QString earlierTitle READ earlierTitle NOTIFY changed)  // "10 legs flown · 9 on time"
public:
    using Read = std::function<blocktime::FlightBoard(std::chrono::sys_seconds)>;
    FlightBoardModel(Read read, QObject* parent = nullptr);
    void setRecording(bool open);                   // while true, refresh() does nothing (D-144)
    void refresh(std::chrono::sys_seconds now);
};
```

- [ ] **Step 1: Write the failing tests** (a fake `Read` returning hand-built boards)
  - `FlightBoardModel.UnavailableWhenNoShips`: an empty board gives `available` false, counts 0, titles "0 ships",
    "0 legs", "0 legs flown · 0 on time".
  - `FlightBoardModel.ChangedRowUpdatesInPlace`: refresh twice with the same keys, where only row 1's STATUS changes.
    A `QSignalSpy` on `now` sees one `dataChanged` for row 1 and no `modelReset`.
  - `FlightBoardModel.NewKeysReset`: a second refresh with one Later row fewer sees `modelReset` on `later`.
  - `FlightBoardModel.FrozenWhileRecording`: `setRecording(true)`, then a refresh with a different board. The read is
    never called and the rows are unchanged. After `setRecording(false)` and a refresh the rows change.
  - `FlightBoardModel.TonesAsText`: OnTime → "good", Late → "late", Dim → "dim", Plain → "".
- [ ] **Step 2: Run them to see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R FlightBoardModel`
  Expected: build fails.
- [ ] **Step 3: Implement** both classes. The clock uses `displayZone()`, formatted like `localClock` with the
  weekday and day added.
- [ ] **Step 4: Run them to see them pass.**
- [ ] **Step 5: Commit**

  ```powershell
  git add src/flight_board_model.* tests/*flight_board_model* tests/qt_models_test.cpp CMakeLists.txt
  git commit -m "FlightBoardModel: keyed boards so changed rows flip, frozen while recording (D-144, D-340)"
  ```

### Task 4: The page, its boards and the sidebar entry

**Files:**
- Create: `qml/FlightBoardPage.qml`, `qml/BoardRow.qml` (header row, data row and flipping cells),
  `qml/BoardSection.qml` (title, optional fold, header and a Repeater over a `BoardListModel`)
- Modify:
  - `qml/Theme.qml`: `boardColumns: [2, 8, 4, 4, 4, 8, 8, 12, 8]`, `boardRowHot: "#3A424D"`, and the tile colours
    `tileOnTime`/`tileLate`/`tileDim` if the existing tile colours don't cover green, amber and dim;
  - `qml/Sidebar.qml`: a "Flight Board" item after Journeys, with an `enabled` flag;
  - `qml/Main.qml`: the page after JourneysPage, and Money's index moves to 5;
  - `src/app_main.cpp`: build the model with `flightBoard(...)` over the app's connection; a 60 s `QTimer` that
    calls `setRecording(blocktime::recordingOpen(logDir))` then `refresh(now)`; refresh on `RotationWorker::advanced`;
    pass `board` as an initial property;
  - `CMakeLists.txt` (QML files), `README.md` (`--page` numbers).

**Interfaces:**
- Consumes: Task 3's `FlightBoardModel` (properties above). `JourneysPage.openJourney(journeyId)` for a click.
- Produces: `FlightBoardPage { required property FlightBoardModel board; signal journeyRequested(int journeyId);
  property int hotShip: 0 }`, read by Task 5's map.

- [ ] **Step 1: Build `BoardRow`.** One `BoardCell` per column: `property string text`, `property int width`
  (tiles), `property string tone`. It shows the text padded to `width` and upper-cased. On a text change after the
  first fill, it flips tile by tile: a `Timer` with `Theme.flapTickMs` runs only while flipping, and the column delays
  are FlipBoard's. The STATUS and TIME cells take the row's tones, and DEP and ARR are always "dim". The row's background
  is `boardRowHot` when `airplaneId === page.hotShip`; HoverHandler sets `hotShip`, and TapHandler emits
  `journeyRequested(journeyId)`. Then the rotation text column with its left border.
- [ ] **Step 2: Build `BoardSection` and `FlightBoardPage`.** The page has the title "Flight Board" with the clock,
  then the map placeholder (Task 5), then Now, Later today and Earlier today (folded; its fold state lasts for the
  session). The page is in a `Flickable`. Each empty board shows its title with "0 ships" or "0 legs" only.
- [ ] **Step 3: Wire the sidebar and the app.** `enabled: board.available`, and Main's
  `onJourneyRequested: id => { sidebar.currentIndex = 3; journeysPage.openJourney(id) }`.
- [ ] **Step 4: Build and lint**

  Run: `cmake --build --preset x64-debug; cmake --build --preset x64-debug --target blocktime-app_qmllint`
  Expected: no warnings; qmllint reports only ReplayBar's old Info line.
- [ ] **Step 5: Check by eye** with `build\x64-debug\BlockTime.exe --demo --page 4 --grab %TEMP%\board.png`. You
  should see Demo Pacific's ships on Now, legs in Later today, and Earlier today folded. Then check a flip with hot
  reload: leave `--demo` running past a minute boundary where a phase changes, and only that row's STATUS cell flips.
  Read the PNG with the Read tool before going on.
- [ ] **Step 6: Commit**

  ```powershell
  git add qml/FlightBoardPage.qml qml/BoardRow.qml qml/BoardSection.qml qml/Theme.qml qml/Sidebar.qml qml/Main.qml src/app_main.cpp CMakeLists.txt README.md
  git commit -m "The Flight Board screen: Now, Later today and Earlier today, flipping on change (D-340)"
  ```

### Task 5: The map of ships and hover both ways

**Files:**
- Create: `qml/DarkTiles.qml` (the `Plugin { name: "osm" … }` from RouteMap with `tileUrl`, `cacheDir`,
  `userAgent` properties), `qml/FleetMap.qml`
- Modify: `qml/RouteMap.qml` (uses `DarkTiles`), `qml/AirplaneGlyph.qml` (`property bool outlined`,
  `property color colour`; outlined draws a 1.6-unit stroke with no fill), `qml/FlightBoardPage.qml` (the map at
  420 px tall, full width, plus the mockup's legend line), `qml/Main.qml` (map URL, cache and user agent passed in as
  RouteMap's are), `CMakeLists.txt`

**Interfaces:**
- Consumes: `board.planes`, `board.airports`, `FlightBoardPage.hotShip`.
- Produces: `FleetMap { required property var planes; required property var airports; property int hotShip;
  signal hovered(int airplaneId); signal picked(int journeyId); required tileUrl/cacheDir/userAgent }`.

- [ ] **Step 1: Move the tile plugin into `DarkTiles.qml`** and use it in RouteMap. Check that Flights' map still
  draws: `--demo --page 1 --grab %TEMP%\flights.png`, read it.
- [ ] **Step 2: Build `FleetMap`.**
  - A `MapItemView` over `planes`, each a `MapQuickItem` with an `AirplaneGlyph`: `rotation: heading`,
    `outlined: !airborne`, `colour: Theme.rotation`, scaled 1.5× when hot.
  - The label shows for airborne planes and for the hot plane.
  - The airports are dots with ICAO labels.
  - It fits the airports' bounding box once, on the first non-empty `airports`.
  - With no tile URL it draws the plain equirectangular panel instead (call 13).
  - Hover emits `hovered`, which sets the page's `hotShip`; a click emits `picked`.
- [ ] **Step 3: Build, lint and look**

  Run: `cmake --build --preset x64-debug; cmake --build --preset x64-debug --target blocktime-app_qmllint`, then
  `--demo --page 4 --grab %TEMP%\board.png`.
  Expected: no warnings; the map shows Demo Pacific's airports, airborne ships filled and labelled along their tracks,
  parked ships outlined and pointing at their next destinations. Read the PNG.
- [ ] **Step 4: Commit**

  ```powershell
  git add qml/DarkTiles.qml qml/FleetMap.qml qml/RouteMap.qml qml/AirplaneGlyph.qml qml/FlightBoardPage.qml qml/Main.qml CMakeLists.txt
  git commit -m "The Flight Board's map: every ship on the dark tiles, hover linked to its rows (D-340)"
  ```

### Task 6: Version, docs, release check and review

**Files:**
- Modify:
  - `CMakeLists.txt` (`project(blocktime VERSION 0.32.0 ...)`);
  - `docs/rotations.md` (an "As built in 22" section), `docs/roadmap.md` (22 **Done**), `docs/design.md` if it names
    the sidebar's screens;
  - `docs/decisions.md` (D-340 already in; add calls made while building as D-341, Proposed);
  - `docs/progress.md`, `README.md`.

- [ ] **Step 1:** Set the version to 0.32.0.
- [ ] **Step 2: Build both presets and run the tests**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug; cmake --build --preset x64-release; ctest --preset x64-release`
  Expected: no warnings, every test passes in both, and qmllint reports only ReplayBar's old line.
- [ ] **Step 3: Release checks by eye** (`build\x64-release\BlockTime.exe`), reading each PNG:
  - `--demo --page 4 --grab`: the board with Demo Pacific.
  - On a scratch copy of Dave's airline (`--grab` uses one, D-226) with a ship assigned through
    `blocktime-rotations --assign "West Coast Hops - Reverse Rotation" 10`: the board with his real gates.
  - With no rotation ships (a fresh scratch airline): the entry greyed.
- [ ] **Step 4: Review.** Run `requesting-code-review` with a fresh reviewer, then `receiving-code-review`. Fix the
  Critical and Important findings and list the minor ones in progress. Ask the reviewer about Review Focus 1–5, about
  CPU while idle (no timers running between flips), and about any write reaching the database from the board.
- [ ] **Step 5: Docs.**
  - Write "As built in 22" in `docs/rotations.md`.
  - Add the progress entry with "On your next run you should see": the Flight Board after Journeys; your rotation
    ships on Now with statuses that change through the day; Later today and Earlier today; planes on the map; nothing
    flipping while you record. No sim test is needed: the board never talks to the sim.
  - Add D-341 (Proposed) for any calls made while building.
- [ ] **Step 6: Commit and push** (D-121: the session that finishes a milestone pushes `main`)

  ```powershell
  git add -A
  git commit -m "0.32.0: milestone 22, the Flight Board (D-340)"
  git push origin main
  ```
