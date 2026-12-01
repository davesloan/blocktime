# Milestone 18b — The Pilot Logbook Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** a pilot logbook on Fleet's character sheet: flights, hours and average block time for the 737 family, the
777 family and in total, plus the longest flight, computed from the flights Dave has flown himself.

**Architecture:** one read-only query function in `blocktime-core` (`logbook.h`) over `flight`, `airplane`,
`aircraft_type` and `airport`, with its text formatters, tested against an in-memory airline. `AirlineSession`
passes it through, `FleetState` carries it, `FleetModel` turns it into display rows, and `FleetPage.qml` draws the
layout Dave picks from a mockup. No schema change, no migration, nothing written.

**Tech Stack:** C++20 (MSVC), SQLite (sqlite3 C API), GoogleTest, Qt 6 / QML.

**Spec:** D-293 (the logbook) and D-299 (Dave's answers of 2026-11-30, and Claude's calls in this plan), with
`docs/fleet.md` "The Fleet screen" for where it sits. Specs updated in Task 5: `docs/fleet.md`, `docs/design.md` §6.

## Global Constraints

- The logbook counts every row of `flight`: each one is a flight Dave flew himself, deliveries included. Instant
  deliveries make no `flight` row, so they never count (D-299). Background flights (later) must not count.
- Families are `'737'` and `'777'` (`aircraft_type.family`, D-039), always shown in that order, even with 0 flights.
- The Total row's block seconds equal what `hoursFlown()` sums, so the logbook and the slot bar never disagree.
- Hours are tenths, `"{:.1f}"` of seconds / 3600 (as `FleetModel::hoursText`). Average block and the longest flight
  are `h:mm`, minutes rounded to the nearest (`(s + 30) / 60`). An average with 0 flights is `"—"` (U+2014).
- Each row is formatted from its own seconds; the Total from the summed seconds, never from the rounded rows.
- QML only displays: every text comes from C++ with a test. Theme values stay in `qml/Theme.qml`; every QML file
  keeps the GPL header and `import BlockTime`; `blocktime-app_qmllint` reports only ReplayBar's old info line.
- No warnings at `/W4 /permissive- /utf-8`. Both `x64-debug` and `x64-release` build and pass `ctest`.
- Version 0.23.0 (`project(blocktime VERSION 0.23.0 …)`).
- No sim test (D-174): nothing here talks to the sim. Checked with `--grab` on a scratch copy of Dave's airline.

## Findings and Dave's answers (2026-11-30)

- **Dave's answers:** D-293's three plus the **longest flight**. The logbook has "every flight I've flown myself":
  flown deliveries count, instant deliveries don't (they aren't flights).
- **Dave's airline today** (read-only query, 13 flights), the numbers the mockup and the grab should show:

  | | Flights | Hours | Avg block |
  |---|---|---|---|
  | 737 | 9 | 11.7 | 1:18 |
  | 777 | 4 | 6.7 | 1:41 |
  | Total | 13 | 18.4 | 1:25 |

  Longest: KSAN–KSLC, 1:59, 777-300ER N916SX (7,143 s).
- `hoursFlown()` (`src/airline_queries.cpp:101`) sums `unixepoch(block_in_at) − unixepoch(block_out_at)` over
  `flight`; the logbook uses the same expression. `airplane.aircraft_type_id` → `aircraft_type.family`.
- The character sheet's left panel is `Theme.fleetPanelWidth` (280 px) and today shows Slots open, Next slot,
  Hours flown and Cash (`qml/FleetPage.qml:93-222`).

## Decisions (logged while planning, in `docs/decisions.md`)

- **D-298 (Dave):** Journeys, for the milestone 19 brainstorm: their own sidebar screen; legs are added as you go,
  not planned up front; a journey is a loop, complete when it returns to its first origin. Money waits for the
  brainstorm. Supersedes D-144's planning form.
- **D-299 (Dave's answers, and Claude's calls; approved by Dave with the plan, 2026-11-30):**
  - Dave: the longest flight joins D-293's three; every flight Dave flew counts, flown deliveries included.
  - Claude: the longest is by block time, shown with where it parked (`arrival_airport_id`, so a diversion shows
    where it went); a tie goes to the earlier flight.
  - Claude: the logbook's Total replaces the "Hours flown" line; the formats and rounding above.
  - Claude: no per-airplane logbook (the aircraft screen's Record card already shows flights and hours).
  - Claude: version 0.23.0.

## Review Focus

1. **A new airline with no flights:** every row reads 0 / 0.0 / —, and there's no longest line; no divide by zero.
   Pinned in Task 2 (`Logbook.EmptyAirline`) and Task 3 (`FleetModel.LogbookEmpty`).
2. **Only one family flown:** the other family's row still shows, at zero. Pinned in Task 2 (`Logbook.OneFamily`).
3. **A returned airplane's flights:** they stay in the logbook (it's Dave's record, not the fleet's). Pinned in
   Task 2 (`Logbook.ReturnedAirplaneStillCounts`).
4. **Rounded rows that don't add up** (11.7 + 6.7 vs a Total rounded from seconds): the Total comes from the summed
   seconds and equals the slot hours. Pinned in Task 2 (`Logbook.TotalEqualsHoursFlown`).
5. **A diverted longest flight:** it shows the airport it parked at, not the planned destination. Pinned in Task 2
   (`Logbook.LongestShowsWhereItParked`).

---

### Task 1: Mockup of the logbook on the character sheet (stop for Dave)

**Files:**
- Create: `docs/mockups/m18b-logbook.html` (one file, inline CSS, no network, colours copied from `qml/Theme.qml`)

The mockup draws the whole left panel at 280 px (logo, airline name, Slots open, Next slot with its bar, Cash) with
Dave's real numbers from the Findings, in three versions side by side:

- **A. Table:** a header row FLIGHTS · HOURS · AVG BLOCK; rows 737, 777, then TOTAL under a rule in the primary
  text colour; under the table "Longest  KSAN–KSLC  1:59" and a second line "777-300ER · N916SX".
- **B. Family lines:** a line per family, "737  9 flights · 11.7 h · avg 1:18", then the total in the large level
  font ("18.4 h") with "13 flights · avg 1:25" under it, then the longest line as in A.
- **C. Stat tiles:** three small tiles (Flights 13, Hours 18.4, Avg block 1:25), a thin bar split by family hours
  (737 and 777 in two greys, labelled), then the longest line as in A.

Each version drops "Hours flown" (the Total replaces it) and keeps the "Logbook" label above the block.

- [ ] **Step 1:** write the file and open it in the browser pane to check it renders at 280 px.
- [ ] **Step 2:** commit: `Mockup for the pilot logbook on Fleet (D-293, D-299)`.
- [ ] **Step 3: STOP.** Ask Dave to pick A, B or C (or changes). Tasks 2 and 3 can go ahead meanwhile; Task 4
  starts only after his answer. If his pick needs a field Task 3 doesn't produce, add it to Task 3 first.

### Task 2: The logbook in core

**Files:**
- Create: `src/logbook.h`, `src/logbook.cpp` (add to `blocktime-core` in `CMakeLists.txt`)
- Test: `tests/logbook_test.cpp` (add to `blocktime-tests`); `tests/test_airline.h` gains `test77wReading()`

**Interfaces:**
- Produces, in `namespace blocktime`:
  ```cpp
  struct LogbookRow {
      std::string family;            // "737", "777", or "" for the total
      int flights = 0;
      std::int64_t blockSeconds = 0;
  };
  struct LongestFlight {
      std::string originIcao, arrivalIcao, typeCode, registration;
      std::int64_t blockSeconds = 0;
  };
  struct Logbook {
      std::vector<LogbookRow> families;      // always "737" then "777"
      LogbookRow total;
      std::optional<LongestFlight> longest;  // nullopt with no flights
  };
  std::optional<Logbook> readLogbook(db::Database& db);  // nullopt if a read failed
  Logbook emptyLogbook();                                // both families at zero, no longest
  std::string logbookHours(std::int64_t seconds);        // 42195 → "11.7"
  std::string logbookBlockTime(std::int64_t seconds);    // 7143 → "1:59"
  std::string logbookAverage(const LogbookRow& row);     // 9 flights, 42195 s → "1:18"; 0 flights → "—"
                                                         // (blockSeconds / flights in integers, then logbookBlockTime)
  ```
- `test77wReading()`: a `SimbriefReading` for a 777-300ER (base type `B77W`, max passengers 370, weights from the
  type's SimBrief defaults), so a test can lease one with `leaseAirplane`.

- [ ] **Step 1: Write the failing tests** in `tests/logbook_test.cpp`, on `test::testAirline()` plus a leased
  777-300ER, with flights inserted by SQL (a local `insertFlight(db, logId, airplaneId, originId, arrivalId, out, in)`
  like `airline_db_test.cpp`'s):
  - `Logbook.EmptyAirline`: `families` is `{"737", 0, 0}, {"777", 0, 0}`; `total.flights == 0`; `!longest`;
    `logbookAverage(total) == "—"`; `logbookHours(0) == "0.0"`.
  - `Logbook.ByFamily`: two 737 flights (4,000 s, 5,000 s) and one 777 flight (7,143 s): 737 `{2, 9000}`,
    777 `{1, 7143}`, total `{3, 16143}`; `logbookAverage(families[0]) == "1:15"`.
  - `Logbook.OneFamily`: one 777 flight only: the 737 row is still first, at `{0, 0}`.
  - `Logbook.ReturnedAirplaneStillCounts`: a flight on N738BT, then `returnAirplane` on it: still counted.
  - `Logbook.TotalEqualsHoursFlown`: with Dave's three longest flights' seconds (7,143, 6,871, 6,793),
    `total.blockSeconds / 3600.0 == *hoursFlown(db)`.
  - `Logbook.LongestShowsWhereItParked`: the longest flight planned to KSAN but parked at KSHT gives
    `arrivalIcao == "KSHT"`, with its origin, type code and registration.
  - `Logbook.LongestTieGoesToEarlier`: two flights of 6,000 s: `longest` is the one with the earlier block out.
  - `Logbook.Formats`: `logbookHours(42195) == "11.7"`, `logbookHours(66378) == "18.4"`,
    `logbookBlockTime(7143) == "1:59"`, `logbookBlockTime(6046) == "1:41"`, `logbookBlockTime(29) == "0:00"`,
    `logbookAverage({"", 13, 66378}) == "1:25"`.
- [ ] **Step 2: Run them and check they fail:** `cmake --build --preset x64-debug` fails on the missing header.
- [ ] **Step 3: Implement.** Two statements: a `GROUP BY t.family` over `flight JOIN airplane JOIN aircraft_type`
  (filled into the fixed `737`, `777` rows; total summed from the rows' seconds), and the longest with
  `ORDER BY seconds DESC, f.block_out_at ASC LIMIT 1` joining `airport` twice (origin, arrival).
- [ ] **Step 4: Run them and check they pass:** `ctest --preset x64-debug -R Logbook`.
- [ ] **Step 5: Commit** — "The pilot logbook in core: flights, hours and average block by family, and the longest
  flight (D-293, D-299)".

### Task 3: The logbook through the session and FleetModel

**Files:**
- Modify: `src/airline_session.h`, `src/airline_session.cpp`, `src/fleet_model.h`, `src/fleet_model.cpp`,
  `src/app_main.cpp:551` (the `fleetState` lambda)
- Test: `tests/qt_models_test.cpp` (the FleetModel section), `tests/airline_session_test.cpp`

**Interfaces:**
- Consumes: `readLogbook`, `emptyLogbook`, `logbookHours`, `logbookBlockTime`, `logbookAverage` (Task 2).
- Produces:
  - `blocktime::Logbook AirlineSession::logbook();` — `readLogbook(*db_).value_or(emptyLogbook())`, and
    `emptyLogbook()` with no database.
  - `FleetState` gains `blocktime::Logbook logbook = blocktime::emptyLogbook();`.
  - `FleetModel` gains `Q_PROPERTY(QVariantList logbookRows READ logbookRows NOTIFY changed)`: three maps,
    `{label, flights, hours, average}`, all strings, labels `"737"`, `"777"`, `"Total"`; and
    `Q_PROPERTY(QString longestRoute …)` (`"KSAN–KSLC  1:59"`, U+2013 dash, two spaces) and
    `Q_PROPERTY(QString longestAirplane …)` (`"777-300ER · N916SX"`), both `""` with no flights.
  - `hoursText` stays (other code may read it); the QML stops showing it if Dave's pick drops it.

- [ ] **Step 1: Write the failing tests:**
  - `FleetModel.LogbookRows`: `sampleFleetState()` with Dave's numbers (737 `{9, 42195}`, 777 `{4, 24183}`, total
    `{13, 66378}`, longest KSAN–KSLC 7,143 s 777-300ER N916SX): row 0 is `{"737", "9", "11.7", "1:18"}`, row 2 is
    `{"Total", "13", "18.4", "1:25"}`; `longestRoute() == "KSAN–KSLC  1:59"`;
    `longestAirplane() == "777-300ER · N916SX"`.
  - `FleetModel.LogbookEmpty`: `FleetState{}`: three rows, each `flights "0"`, `hours "0.0"`, `average "—"`;
    both longest texts `""`.
  - `AirlineSessionTest.LogbookFromTheDatabase` (a `TEST_F` like the file's others): a session whose airline has
    one flight gives `logbook().total.flights == 1`.
- [ ] **Step 2: Run them and check they fail:** `ctest --preset x64-debug -R "FleetModel|AirlineSession"`.
- [ ] **Step 3: Implement**, and set `s.logbook = airline.logbook();` in `app_main.cpp`'s `fleetState`.
- [ ] **Step 4: Run them and check they pass:** the same command.
- [ ] **Step 5: Commit** — "Fleet's model carries the logbook (D-293)".

### Task 4: The logbook on the character sheet, as Dave picked

**Files:**
- Modify: `qml/FleetPage.qml` (the left panel), `qml/Theme.qml` (any new size or colour)

- [ ] **Step 1:** build the picked layout from `page.fleet.logbookRows`, `longestRoute` and `longestAirplane` in
  place of the "Hours flown" `Stat` (unless Dave kept it). Delegates use `required` properties.
- [ ] **Step 2:** check with the debug build's hot reload and `--demo`, then `BlockTime.exe --grab` on a scratch copy
  of Dave's airline (D-226): the Fleet page shows the Findings' numbers. qmllint reports only ReplayBar's info line.
- [ ] **Step 3: Commit** — "The pilot logbook on Fleet's character sheet, as Dave picked (D-293, D-299)".

### Task 5: Release: docs, version, verification, review, push

**Files:**
- Modify: `CMakeLists.txt` (0.23.0), `docs/fleet.md` (the left panel: the logbook replaces Hours flown),
  `docs/design.md` §6 (The Fleet screen), `docs/roadmap.md` (18b built), `docs/decisions.md` (D-299 completed with
  Dave's pick; any calls made while building as one entry under the next free number), `docs/progress.md`

- [ ] **Step 1:** `cmake --build --preset x64-debug`, `cmake --build --preset x64-release`,
  `ctest --preset x64-debug`, `ctest --preset x64-release`, qmllint. Expected: no warnings, all tests pass, only
  ReplayBar's info line.
- [ ] **Step 2:** `superpowers:requesting-code-review`, then `superpowers:receiving-code-review`. Fix with tests that
  fail first.
- [ ] **Step 3:** the progress entry (done, verified, unverified, what Dave should see), commit, push `main` (D-121).

## What Dave should see on 0.23.0 (for the progress entry and the reply)

1. BlockTime shows v0.23.0. Fleet's character sheet has a Logbook block in the layout he picked, and no separate
   "Hours flown" line.
2. With his 13 flights: 737 9 / 11.7 / 1:18, 777 4 / 6.7 / 1:41, Total 13 / 18.4 / 1:25, and the longest
   KSAN–KSLC 1:59 on the 777-300ER N916SX.
3. After his next flight is settled, the flight's family row, the Total and (if it ran longer than 1:59) the longest
   line change when he opens Fleet, and the Total still matches the hours on the Next slot bar.
