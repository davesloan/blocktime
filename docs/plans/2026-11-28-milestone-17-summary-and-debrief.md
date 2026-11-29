# Milestone 17 — The summary and the debrief restyled Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** the Flight Summary and the debrief look like the `Summary` and `Debrief` boards on the design canvas: the map
with the altitude-coloured track and readouts, the score and "what this flight moved forward" cards, the settled money
on the dispatch report's ring and board with what moved since dispatch, and a debrief page with the score's working,
Claude's review with "…more", the checks as lamps under the six stages, and the landing on a drawn runway.

**Architecture:** every number, text and colour band is worked out in plain C++ in `blocktime-core` (new modules
`track_bands`, `flight_summary`, `flight_milestones`, `settled_money`, plus additions to `debrief_score` and
`runway_match`), with GoogleTest tests. `FlightListModel::summary(row)` turns them into one map that both Your Flight
and Flights already read; QML only draws it. The money card is lifted out of `DispatchReport.qml` into a component
both screens use. One recorder change: the sim's displaced threshold lengths are read with a second facility
request, so the touchdown's distance past the threshold is logged and stored (migration 14).

**Tech Stack:** C++20, SQLite (sqlite3 C API), nlohmann/json, SimConnect (MSFS 2020 SDK), GoogleTest, Qt 6 / QML
(QtLocation for the map).

**Spec:** `docs/dispatch.md` sections "The flight summary" and "The debrief" (D-235); the canvas
https://claude.ai/artifact/N81DAojKWXThKyjb9itke7, boards `Summary` and `Debrief` (their numbers are made up);
`docs/debrief.md` sections 2–4 (the checks, the landing, the score). Dave's answers on 2026-11-28 (this session):
milestones now, a small set computed from the database; the distance past the threshold measured from the real
(displaced) threshold, read from the sim, new flights only; the aim-point zone 1,000–2,000 ft past the threshold.

## Global Constraints

- QML only displays (CLAUDE.md): workings, deltas, texts, bands and milestones come from C++ with tests.
- Every colour, size and font in `qml/Theme.qml` (D-054); dark only; no continuous animation (the board's flip runs
  once; the ring's hover is a short transition).
- Every QML file starts with the GPL header and `import BlockTime`; `pragma ComponentBehavior: Bound`; `required`
  properties in delegates; `qmllint` reports only ReplayBar's old info line.
- No warnings at `/W4 /permissive- /utf-8`. Debug and `x64-release` both build and pass the tests (Dave runs release).
- Database: migration 14 (schema 14), in a transaction, tested from empty through every migration; `STRICT`; stored
  measurements are never rewritten (D-160): old flights get NULL / `''` in the new columns.
- Stored measurements, not results: the rule texts, stars and score stay in `debrief_score.cpp` and nowhere else.
- Money: integer cents; lines are multiples of $5 (D-080); the summary shows the ledger's amounts, never recomputed ones.
- Never invent sim behaviour: the threshold fields are read for the first time here; what they return is recorded in
  `docs/notes/msfs-observed-behaviour.md` after Dave's next flight, and listed as unverified until then.
- Version 0.20.0 (`project(blocktime VERSION 0.20.0 …)` in `CMakeLists.txt`).
- Minus signs in user-facing text are U+2212 (`−`), as elsewhere in the app.

## Decisions (logged while planning, in `docs/decisions.md`)

- **D-261 (Dave, Accepted): milestones on the summary, now.** Computed from the database every time they're shown,
  never stored. At most three, in this order: the arrival count at the airport landed at ("First arrival at KSJC";
  then the 5th, 10th, 25th, 50th, 100th and every further 100th), "Smoothest landing in the BBJ2 so far" (the lowest
  sink of that type's measured landings, with at least one earlier), "Best score so far" (above every earlier scored
  flight, with at least one earlier). "So far" means flights blocked in before this one. "First flight at FL400" is
  left out: cruise levels are only in the plans.
- **D-262 (Dave, Accepted): the touchdown on the runway.** The recorder reads each runway end's displaced threshold
  (`PRIMARY_THRESHOLD` / `SECONDARY_THRESHOLD`, PAVEMENT `LENGTH` and `ENABLE`) with a second facility request, so a
  failure there can't lose the runways; the touchdown's distance past the landing threshold and its signed offset from
  the centreline are logged in `landing_runway` and stored (migration 14). Information only, never scored (D-122).
  The aim-point zone drawn is 1,000–2,000 ft past the threshold. New flights only.
- **D-264 (Dave, Accepted): every time on screen in the PC's local time** ("a nice record of when I actually flew
  the flight in the sim"), in the dashboard's `10:23 AM` form, with local dates too; storage and the log stay UTC.
  Supersedes D-263's OUT · IN in UTC.
- **D-263 (Claude, Proposed): the calls in this plan.** Listed under "Calls made in this plan" below.

## Calls made in this plan (D-263, Proposed, for Dave)

- **Altitude colours by share of the flight's highest altitude:** below 10% red ("ground"), below 40% yellow
  ("low"), below 80% green ("middle"), else blue ("cruise"), the canvas's four colours. A short hop still shows blue at
  its top.
- **The settled workings are worked out again** from the accepted breakdown and the flight's stored block time and fuel
  (`settleAccepted`, the same call settling made), never stored twice. If any line's amount disagrees with the ledger,
  the summary shows the ledger's lines without workings or tags. Flights settled before dispatch (no accepted
  breakdown) show "Settled before the dispatch report: no working kept."
- **What moved, and why:** crew and maintenance "N minutes longer (shorter) than planned" (the actual block against
  the plan's at the last import); fuel "N lb more (less) fuel added than planned" (fuel out less fuel on record,
  against the plan's ramp fuel less fuel on record); the profit "−$60 vs the dispatch report ($8,760)". A cost's tag is
  the change in what was paid (`+$30` = paid $30 more); the profit's is signed.
- **Readouts:** BLOCK against the plan's block time; FUEL USED (fuel out − fuel in) against SimBrief's taxi + enroute
  burn (the stored OFP's `fuel.taxi` plus `enroute_burn_lb`; without `fuel.taxi`, the burn alone); OUT · IN in local time
  (D-264), under it the plan's cruise level and the flown distance. A sub line is amber when the flight used more
  than the plan, muted otherwise.
- **Cash** on the progress card: the ledger's sum up to and including this flight's last money line, so an old flight
  on Flights shows the cash as it was then. Hours likewise: the flights blocked in up to this one.
- **Touchdown words** by sink: ≤ 240 fpm "Smooth", ≤ 360 "Soft", ≤ 600 "Firm", ≤ 900 "Hard", above "Very hard"
  (the stars' sink bands). Under 1 m off is "on the centreline".
- **The lamps' short names and rule texts** (the table in Task 5).
- **The thresholds' own log line**, `airport_thresholds`, written when that request ends; the recorder merges it into
  the runways it already has. Readers that don't know it ignore it.
- **The landing drawing** shows the first 3,000 ft of the runway to scale (further when the touchdown is past 2,500
  ft: to the touchdown + 500 ft), 45 m wide for the sideways offset whatever the runway's real width.
- **A flight without a debrief** (not measured) shows the summary's score card as "No debrief for this flight" with no
  Debrief button.

## Review Focus

1. **An old flight on Flights** (settled before dispatch, before D-262, before measuring): no accepted breakdown, no
   threshold distance, no runway name, maybe no debrief. The summary must still draw: ledger lines without tags, the
   centreline-only drawing, "No debrief". Tests in Tasks 4, 10 and 11.
2. **A delivery flight** (no fares, a loss): the settled ring is the costs, no fares row, the centre says "Loss"; the
   profit tag compares two losses. Test in Task 10.
3. **A diversion:** the arrival count is for the airport landed at, the readouts still compare with the plan, the
   destination altimeter's "not checked" lamp shows its reason. Test in Task 9.
4. **A flight whose plan row has no `fuel.taxi`** in its OFP (or a flight with no `flight_plan` row): FUEL USED shows
   no plan line rather than a wrong one. Test in Task 8.
5. **A touchdown before the threshold** (negative distance) or on a runway with no threshold read: "120 ft short of
   the threshold" / no distance, never a crash or a 0 shown as measured. Tests in Tasks 3 and 5.

---

### Task 1: The spec

**Files:**
- Modify: `docs/dispatch.md` (the summary's milestones settled;
  the touchdown measured; "As built (milestone 17)" left for Task 14), `docs/debrief.md` §3 (the touchdown distance
  and signed offset, information only) and §6 (point at `dispatch.md` for the new look).

- [ ] **Step 1:** make the three docs say what D-261 and D-262 settled.
- [ ] **Step 2:** commit: `Milestone 17's spec: milestones and the touchdown on the runway (D-261, D-262)`.

### Task 2: Displaced thresholds from the sim (recorder)

**Files:**
- Modify: `src/runway_match.h/.cpp`, `src/sim_connection.cpp`, `src/recorder.cpp`, `src/flight_replay.cpp` (line 60's
  list of non-flight events gets `airport_thresholds`)
- Test: `tests/runway_match_test.cpp`, `tests/recorder_test.cpp` (or the recorder's existing test file)
- Docs: `docs/recorder.md` (the new event), `docs/notes/msfs-observed-behaviour.md` ("read from 0.20.0, unverified")

**Interfaces:**
- Produces, in `runway_match.h`:
  - `struct Pavement { double lengthM = 0; int enable = 0; };` (the SDK's PAVEMENT LENGTH and ENABLE as read)
  - `Runway` gains `std::optional<Pavement> primaryThreshold, secondaryThreshold;` (nullopt: not read)
  - `std::optional<double> displacedThresholdM(const Runway& r, bool primaryEnd);` — nullopt when not read; the length
    when `enable != 0`, else 0.
  - `nlohmann::json thresholdsJson(const AirportRunways&)` and `void mergeThresholds(AirportRunways& into, const
    nlohmann::json& airportThresholds)`: the event's data is `{"icao", "runways": [{primary_number,
    primary_designator, secondary_number, secondary_designator, "primary_threshold": {"length_m", "enable"},
    "secondary_threshold": {...}}]}`; merging matches runways on the four numbers and ignores ones it can't match.
  - `toJson(AirportRunways)` / `airportRunwaysFromJson` carry `primary_threshold` / `secondary_threshold` objects when
    known, and read logs without them as nullopt.

- [ ] **Step 1: Write the failing tests** — `RunwayMatch.ThresholdJsonRoundTrip` (a runway with primary {300.5, 1}
  and no secondary survives `toJson` → `airportRunwaysFromJson`; secondary stays nullopt);
  `RunwayMatch.OldRunwayJsonHasNoThresholds` (a 0.19 `airport_runways` line → both nullopt);
  `RunwayMatch.DisplacedThresholdUsesEnable` ({300, 1} → 300; {300, 0} → 0; nullopt → nullopt);
  `RunwayMatch.MergeThresholdsMatchesOnNumbers` (two runways 09/27 and 14L/32R; an event naming only 14L/32R sets
  that one's and leaves 09/27's nullopt; an unknown 01/19 is ignored).
- [ ] **Step 2:** run `ctest --preset debug -R RunwayMatch`; expected: the four fail to compile/fail.
- [ ] **Step 3: Implement** the structs and functions above.
- [ ] **Step 4: The request** in `sim_connection.cpp`: a new definition `DEF_THRESHOLDS` (next free id) built from
  `"OPEN AIRPORT", "LATITUDE", "OPEN RUNWAY", "PRIMARY_NUMBER", "PRIMARY_DESIGNATOR", "SECONDARY_NUMBER",
  "SECONDARY_DESIGNATOR", "OPEN PRIMARY_THRESHOLD", "LENGTH", "ENABLE", "CLOSE PRIMARY_THRESHOLD", "OPEN
  SECONDARY_THRESHOLD", "LENGTH", "ENABLE", "CLOSE SECONDARY_THRESHOLD", "CLOSE RUNWAY", "CLOSE AIRPORT"`, requested
  with its own request id right after each airport's `DEF_RUNWAYS` request, in its own map (not `airportRequests_`).
  Records: `SIMCONNECT_FACILITY_DATA_RUNWAY` is four `int32`; each `SIMCONNECT_FACILITY_DATA_PAVEMENT` that follows is
  `float32 length, int32 enable`, the first after a runway its primary threshold and the second its secondary (the
  SDK page shows child data following its parent; this order is the assumption to check on Dave's next flight). Its
  `FACILITY_DATA_END` hands the result to the recorder like the runways do. A record smaller than expected is skipped.
- [ ] **Step 5: The recorder** logs `airport_thresholds` with `thresholdsJson`, then `mergeThresholds` into the airport
  it already holds (the runways come first; if they haven't, it keeps the thresholds and merges when they do). Test
  `Recorder.MergesThresholdsIntoRunways`: runways then thresholds → the tracker's runway list has the thresholds; the
  event is in the log.
- [ ] **Step 6:** run the RunwayMatch and Recorder tests; expected PASS. Build with no warnings.
- [ ] **Step 7:** commit: `Read displaced thresholds with their own facility request (D-262)`.

### Task 3: The touchdown on the runway (recorder)

**Files:**
- Modify: `src/runway_match.h/.cpp`, `src/flight_tracker.h/.cpp`
- Test: `tests/runway_match_test.cpp`, `tests/flight_tracker_test.cpp`

**Interfaces:**
- Consumes: `Runway`, `displacedThresholdM` (Task 2); the touchdown's `lat`/`lon` (`Touchdown`, `touchdown_capture.h`).
- Produces:
  - `RunwayName` gains `std::optional<Runway> runway; bool primaryEnd = true;` (the runway and end `nameRunway` chose).
  - `struct TouchdownSpot { double pastThresholdM = 0; double offCentrelineM = 0; };` — along the landing direction
    from the landing threshold (negative: short of it); sideways, right of the landing direction positive.
  - `std::optional<TouchdownSpot> touchdownSpot(const Runway& r, bool primaryEnd, double lat, double lon);` — nullopt
    when that end's threshold wasn't read. The landing threshold is the runway end (centre − length / 2 along the
    landing heading; the SDK's LENGTH includes displaced thresholds) moved in by `displacedThresholdM`.
  - `landing_runway` gains `touchdown_past_threshold_m` (whole metres) and `touchdown_off_centreline_m` (one decimal),
    only when `touchdownSpot` gives a value.

- [ ] **Step 1: Write the failing tests** — a runway at (0, 0), heading 090, 3,000 m long, primary threshold {300, 1},
  secondary {0, 1}; metres to degrees at the equator (lon = x / 111,320, lat = y / 110,574):
  `RunwayMatch.TouchdownPastDisplacedThreshold`: landing on 09 at x = −800 m (threshold at −1,200), 5 m south →
  `pastThresholdM` 400 ± 1, `offCentrelineM` +5 ± 0.5 (south is right of 090).
  `RunwayMatch.TouchdownOnSecondaryEnd`: landing on 27 at x = +1,000 m, 3 m south → past 500 ± 1, off −3 ± 0.5.
  `RunwayMatch.TouchdownShortOfThreshold`: on 09 at x = −1,300 → past −100 ± 1.
  `RunwayMatch.TouchdownWithoutThreshold`: secondary nullopt → `touchdownSpot(r, false, …)` is nullopt.
  `FlightTracker.LandingRunwayLogsTouchdownSpot`: a scripted landing on that runway logs both fields;
  `FlightTracker.LandingRunwayWithoutThresholdsHasNoSpot`: thresholds nullopt → neither field is in the event.
- [ ] **Step 2:** run them; expected FAIL.
- [ ] **Step 3: Implement** `touchdownSpot` (use the file's existing `project`/east-north helper) and the
  `RunwayName` fields; `FlightTracker` keeps the touchdown's lat/lon when it logs `touchdown` and adds the fields at
  `landing_runway`.
- [ ] **Step 4:** run them; expected PASS. Run the whole `blocktime-tests`: the existing landing fixtures still pass
  (their logs have no thresholds, so nothing changes).
- [ ] **Step 5:** commit: `Log where the wheels touched: past the threshold and off the centreline (D-262)`.

### Task 4: Migration 14 and the stored landing

**Files:**
- Modify: `src/airline_db.cpp` (`kMigration14`, `kMigrations`), `src/debrief_measure.h/.cpp` (`LandingFacts`,
  `landingFacts`), `src/debrief_store.cpp`
- Test: `tests/airline_db_test.cpp`, `tests/debrief_measure_test.cpp`, `tests/debrief_store_test.cpp`
- Docs: `docs/database.md` (schema 14, flight_landing's new columns), `docs/debrief.md` §7

**Interfaces:**
- Produces: `LandingFacts` gains `std::string runway;` ("" none named), `std::optional<int> pastThresholdM,
  touchdownOffCentrelineDm;` (nullopt: not measured). `landingFacts` reads them from `landing_runway`'s `runway`,
  `touchdown_past_threshold_m` and `touchdown_off_centreline_m` (× 10, rounded).
- Migration 14, exactly:
  ```sql
  ALTER TABLE flight_landing ADD COLUMN runway TEXT NOT NULL DEFAULT '';
  ALTER TABLE flight_landing ADD COLUMN past_threshold_m INTEGER
    CHECK (past_threshold_m IS NULL OR past_threshold_m BETWEEN -5000 AND 10000);
  ALTER TABLE flight_landing ADD COLUMN touchdown_off_centreline_dm INTEGER;
  ```

- [ ] **Step 1: Write the failing tests** — `AirlineDb.Migration14AddsLandingColumns` (empty → 14: the three columns
  exist; a row written at 13 reads back `''`, NULL, NULL); `DebriefMeasure.LandingReadsTouchdownSpot` (a
  `landing_runway` with `runway` "30L", 360 m, −1.8 m → "30L", 360, −18); `DebriefMeasure.OldLandingHasNoSpot` (the
  `flight-kbfi-kpdx` fixture → runway as logged, both nullopt); `DebriefStore.LandingSpotRoundTrip` (store and load:
  equal; nullopt stays nullopt).
- [ ] **Step 2:** run them; expected FAIL.
- [ ] **Step 3: Implement** the migration, the fields, the reading and the store's columns.
- [ ] **Step 4:** run them and the whole suite; expected PASS (the migration-chain test builds 0 → 14).
- [ ] **Step 5: Dry run** with the release build on a scratch copy of Dave's airline (`--data-dir`, D-226): schema
  13 → 14, `blocktime.before-schema-14.db` made, `PRAGMA foreign_key_check` empty, `integrity_check` ok, ledger total
  unchanged. Record the numbers for the progress entry.
- [ ] **Step 6:** commit: `Migration 14: the landing's runway and touchdown spot (D-262)`.

### Task 5: The debrief's texts: lamps, rules, the score's working, the next star

**Files:**
- Modify: `src/debrief_score.h/.cpp`
- Test: `tests/debrief_score_test.cpp`

**Interfaces:**
- Consumes: `Stage` (`flight_stages.h`), `LandingFacts` (Task 4).
- Produces:
  - `CheckOutcome` gains `std::string id, shortLabel, rule; Stage stage = Stage::PreDeparture;`
  - `std::string scoreBreakdown(const ScoredFlight& s);`
  - `std::string nextStarText(const LandingFacts& f, Family family);`
  - `std::string touchdownLine(const LandingFacts& f);`
  - `inline constexpr int kAimZoneFromFt = 1000, kAimZoneToFt = 2000;` (information only, D-262)
- The fourteen checks, in their existing order (rule texts built from the file's constants, not typed numbers):

| id | shortLabel | stage | rule |
|---|---|---|---|
| beacon | Beacon before push | PreDeparture | Passes at 10 s or less. |
| belts_departure | Seat belts to TA | Departure | Passes when on throughout. |
| taxi_speed | Taxi speed | Departure | Passes at 30 kt or less. |
| origin_altimeter | Origin altimeter | Departure | Passes within 1 hPa. |
| takeoff_lights | Lights for takeoff | Departure | Passes with strobes and landing lights on. |
| speed_250 | 250 kt below 10,000 | Climb | Passes with 10 s or less above 260 kt. |
| std | STD by TA | Climb | Passes at 60 s or less. |
| belts_descent | Seat belts, descent | Descent | Passes when on throughout. |
| destination_altimeter | Dest. altimeter | Descent | Passes at 60 s or less (old rule: within 1 hPa). |
| landing_lights | Landing lights <10,000 | Descent | Passes when on from a minute after 10,000 ft. |
| stable | Stable at 1,000 ft | Arrival | Passes with gear down, landing flaps, sink 1,000 fpm or less, VREF −5 to +20 kt and lined up. |
| strobes_off | Strobes off | Arrival | Passes at 180 s or less. |
| apu_off | APU off by TA | Climb | Passes when off by the transition altitude. |
| apu_gate | APU on at the gate | Arrival | Passes when on by engine shutdown; a miss costs 2 points. |

  (The destination altimeter's rule is the one its stored part uses: "Passes within 1 hPa." for a
  `destination_baro_off_tenths` flight.)

- [ ] **Step 1: Write the failing tests:**
  - `DebriefScore.ChecksCarryStageAndShortLabel`: the spike's measurements → `checks[0]` is {"beacon", "Beacon before
    push", PreDeparture}; `checks[12]` {"apu_off", Climb}; every check has a non-empty rule.
  - `DebriefScore.BreakdownOneMissAndThreeStars`: one 6-point miss, ★3 → `"100 − 6 for one missed check − 8 for a ★3
    landing"`.
  - `DebriefScore.BreakdownSpike`: the spike (five misses, ★3) → `"100 − 30 for five missed checks − 8 for a ★3
    landing"`.
  - `DebriefScore.BreakdownApuGateCountsTwo`: APU-at-gate miss only, ★5 → `"100 − 2 for one missed check"`.
  - `DebriefScore.BreakdownClean`: no misses, ★5 → `"100: no missed checks and a ★5 landing"`.
  - `DebriefScore.BreakdownNoLanding`: one miss, no landing → `"100 − 6 for one missed check; no landing logged"`.
  - `DebriefScore.NextStarSpike`: 591 fpm, 1.47 G, no bounce, VREF +0 → `"★5 needs 240 fpm or less, ★4 360 or less.
    Nothing else took a star off."`.
  - `DebriefScore.NextStarNamesBounce`: 300 fpm with one bounce (★3) → `"★5 needs 240 fpm or less. A bounce took a
    star off."`.
  - `DebriefScore.NextStarTopMarks`: 200 fpm clean → `"Top marks."`.
  - `DebriefScore.TouchdownLineMeasured`: 562 fpm, past 360 m, off −18 dm → `"Firm, 1.8 m left of the centreline,
    1,180 ft past the threshold"` (feet rounded to 10).
  - `DebriefScore.TouchdownLineOnCentreline`: 300 fpm, off 4 dm → `"Soft, on the centreline, …"`.
  - `DebriefScore.TouchdownLineShort`: past −37 m → `"…, 120 ft short of the threshold"`.
  - `DebriefScore.TouchdownLineOldFlight`: no spot, offCentrelineDm 27 → `"Firm, 2.7 m off the centreline"`.
- [ ] **Step 2:** run `ctest --preset debug -R DebriefScore`; expected FAIL.
- [ ] **Step 3: Implement.** The breakdown sums the missed points ("− N for <count> missed check(s)", count words one
  to ten, then digits) and the landing's points ("− N for a ★S landing", left out at 0), with " (never below 0)" when
  the score was floored. The next star lists the sink bands better than the sink's own band, then each other rule that
  cost a star ("A bounce took a star off." / "N bounces took N stars off.", "Bank above 5° took a star off.", "Pitch
  outside 0–8° took a star off." with the family's limit, "Speed outside VREF ±10 kt took a star off.", "1.7 G or more
  capped it at ★2." / "2.0 G or more capped it at ★1.", "15 kt of crosswind gave a star back.") or "Nothing else took
  a star off."
- [ ] **Step 4:** run them; expected PASS.
- [ ] **Step 5:** commit: `The debrief's lamps, rules and the score's working in core (D-235)`.

### Task 6: Local times everywhere (D-264)

**Files:**
- Create: `src/local_time.h/.cpp` (in `blocktime-core`)
- Modify: `src/flight_list_model.h/.cpp` (the list's date and out/in, the summary's date and times, the replay note's
  date), `src/flight_stages.cpp` (its `hhmmZ`), `src/dispatch_model.cpp` ("PLAN · GENERATED 2:02 PM"),
  `qml/FlightPanel.qml` (`utcHhmm` becomes local, `Qt.formatTime(d, "h:mm AP")`), `src/review_writer.cpp` (the
  debrief's input: clock times local, and one line saying so with the UTC offset, so a time Claude quotes matches the
  screens; `blocktime-debrief` prints the same)
- Test: `tests/local_time_test.cpp`, the existing `flight_stages`, `review_writer` and qt `FlightListModel` tests
- Docs: `docs/design.md` (a line under the UI conventions: every time shown is the PC's local time), `docs/debrief.md`
  §5 (the input's times)

**Interfaces:**
- Produces, in `local_time.h`:
  - `std::string localClock(std::string_view isoUtc, const std::chrono::time_zone* zone = std::chrono::current_zone());`
    — "10:23 AM", the dashboard's `h:mm AP` form; "" for an instant it can't parse.
  - `std::string localDate(std::string_view isoUtc, const std::chrono::time_zone* zone = std::chrono::current_zone());`
    — "25 Nov 2026" (English month names whatever Windows is set to, as today).
  - `std::string localDayMonth(std::string_view isoUtc, const std::chrono::time_zone* zone = std::chrono::current_zone());` — "25 Nov".
  - `std::string utcOffsetText(std::string_view isoUtc, const std::chrono::time_zone* zone = std::chrono::current_zone());` — "UTC−8".
- Every function in the files above that formats a time takes the zone the same way, so tests pass
  `std::chrono::locate_zone("America/Los_Angeles")` and don't depend on the machine's zone. `FlightListModel` takes the
  zone in its constructor (default `current_zone()`).
- Unchanged: storage and the event log stay UTC (D-081); the airport-local rules (day or night loads, D-084) still use
  the airport's zone.

- [ ] **Step 1: Write the failing tests** — `LocalTime.ClockInZone` (2026-11-25T18:23:00Z in Los Angeles → "10:23
  AM"); `LocalTime.DateCrossesMidnight` (2026-11-26T06:30:00Z → "25 Nov 2026", "25 Nov", "10:30 PM");
  `LocalTime.SummerOffset` (2026-07-01T19:00:00Z → "12:00 PM", "UTC−7"); `LocalTime.Unparsable` ("" and "garbage" →
  ""); then change the existing tests that expect "…Z" times to the Los Angeles local text.
- [ ] **Step 2:** run them; expected FAIL.
- [ ] **Step 3: Implement** with `std::chrono::zoned_time` (MSVC reads Windows' time zone data, D-084) and switch each
  file above to it.
- [ ] **Step 4:** run both test suites; expected PASS. `--demo --grab` of Flights: the list and the summary read
  "10:23 AM"; no "Z" left on any screen (`grep` the QML and the model files for `+ "Z"` / `u'Z'`).
- [ ] **Step 5:** commit: `Every time on screen in the PC's local time (D-264)`.

### Task 7: The track in altitude colours

**Files:**
- Create: `src/track_bands.h/.cpp` (in `blocktime-core`'s source list)
- Test: `tests/track_bands_test.cpp`

**Interfaces:**
- Consumes: `TrackPoint` (`flight_history.h`).
- Produces: `enum class AltitudeBand { Ground, Low, Middle, Cruise };`, `struct TrackRun { AltitudeBand band; std::vector<TrackPoint> points; };`,
  `std::vector<TrackRun> altitudeRuns(const std::vector<TrackPoint>& track);`, `std::string_view bandName(AltitudeBand)`
  ("ground", "low", "middle", "cruise").

- [ ] **Step 1: Write the failing tests** — `TrackBands.SplitsByShareOfHighest` (altitudes 0, 2,000, 15,000, 38,000,
  40,000, 15,000, 0 → five runs: ground [0, 2,000], low [2,000, 15,000], cruise [15,000, 38,000, 40,000], low
  [40,000, 15,000], ground [15,000, 0]; each run after the first starts with the previous run's last point); `TrackBands.EmptyTrack` (→ no runs);
  `TrackBands.FlatZeroIsGround` (all 0 → one ground run).
- [ ] **Step 2:** run; expected FAIL. **Step 3:** implement (shares: < 0.10, < 0.40, < 0.80, else cruise).
  **Step 4:** run; expected PASS.
- [ ] **Step 5:** commit: `The track split into altitude bands for the summary's map`.

### Task 8: The summary's readouts and progress

**Files:**
- Create: `src/flight_summary.h/.cpp`
- Modify: `src/airline_queries.h/.cpp` (`hoursFlownAsOf`, `cashAfterFlight`)
- Test: `tests/flight_summary_test.cpp`

**Interfaces:**
- Consumes: `FlightView` (`airline_queries.h`), `slotsEarned`, `hoursForSlot`, `kMaxSlots` (`leasing.h`),
  `localClock` (Task 6; `summaryReadouts` takes the zone as its last parameter, defaulting to `current_zone()`).
- Produces:
  - `struct PlanFacts { long long estBlockS = 0; std::optional<int> burnLb; int cruiseAltitudeFt = 0; };`
    `std::optional<PlanFacts> flightPlanFacts(db::Database&, std::string_view logFlightId);` — burn is the OFP's
    `fuel.taxi` + `enroute_burn_lb`; nullopt burn without `fuel.taxi`; nullopt without a `flight_plan` row.
  - `struct Readout { std::string label, value, unit, sub; bool over = false; };`
    `std::vector<Readout> summaryReadouts(const FlightView&, const std::optional<PlanFacts>&, std::optional<double> distanceNm);`
    — three: {"BLOCK", "1:48", "", "plan 1:44 · +4m", true}, {"FUEL USED", "6,040", "lb", "plan 5,899 · +141", true},
    {"OUT · IN", "10:23 AM · 12:11 PM", "", "FL400 · 365 nm", false}. "on plan" when the difference is 0; sub "" when
    the plan part is missing (the distance alone when only that is known).
  - `std::optional<double> hoursFlownAsOf(db::Database&, std::string_view logFlightId);` (block hours of flights
    blocked in at or before it) and `Cents cashAfterFlight(db::Database&, std::string_view logFlightId);` (ledger sum
    up to its largest `ledger_line_id`).
  - `struct Progress { double hoursBefore = 0, hoursAfter = 0, slotFromHours = 0, nextSlotHours = 0; int nextSlot = 0; bool allOpen = false; };`
    `Progress progressFor(double hoursBefore, double hoursAfter);` with texts `"48.0 h flown"`, `"+1.8"`, `"slot 5 at
    60 h"` / `"All 20 slots open"` from `std::string progressHoursText(const Progress&)`,
    `progressShareText`, `progressSlotText`.

- [ ] **Step 1: Write the failing tests** — `FlightSummary.ReadoutsAgainstPlan` (block 6,480 s vs 6,240 → "1:48",
  "plan 1:44 · +4m", over; fuel out 20,000 in 13,960, burn 5,899 → "6,040", "plan 5,899 · +141", over; FL400, 365.2 nm
  → "FL400 · 365 nm"); `FlightSummary.ReadoutsUnderPlanNotOver` (−3 min → "plan 1:44 · −3m", not over);
  `FlightSummary.NoTaxiFuelNoBurnLine` (a stored OFP without `fuel.taxi` → FUEL USED sub ""); `FlightSummary.NoPlanRow`
  (no `flight_plan` → BLOCK and FUEL USED subs "", OUT · IN sub "365 nm"); `FlightSummary.ProgressToNextSlot`
  (46.2 → 48.0 h: "48.0 h flown", "+1.8", "slot 7 at 50 h", the bar from 40 h; `slotsEarned(48)` is 6); `FlightSummary.AllSlotsOpen` (200 h → "All 20 slots open");
  `FlightSummary.HoursAndCashAsOfAnOldFlight` (three settled flights in a test db: the middle one's hours count the
  first two, its cash stops at its last line).
- [ ] **Step 2:** run; expected FAIL. **Step 3:** implement. **Step 4:** run; expected PASS.
- [ ] **Step 5:** commit: `The summary's readouts, hours and cash as of the flight`.

### Task 9: Milestones

**Files:**
- Create: `src/flight_milestones.h/.cpp`
- Test: `tests/flight_milestones_test.cpp`

**Interfaces:**
- Consumes: `loadMeasurements`, `scoreFlight` (`debrief_store.h`, `debrief_score.h`).
- Produces: `std::vector<std::string> flightMilestones(db::Database& db, std::string_view logFlightId);` — D-261's
  rules and order, at most three.

- [ ] **Step 1: Write the failing tests** (a test db with flights settled through the real settlement helper the
  other tests use): `FlightMilestones.FirstArrival` → "First arrival at KSJC"; `FlightMilestones.TenthArrival` (ten
  flights into KSJC → the tenth says "10th arrival at KSJC", the ninth says nothing about it);
  `FlightMilestones.DiversionCountsWhereLanded` (planned KSJC, landed KOAK → "First arrival at KOAK");
  `FlightMilestones.SmoothestInType` (BBJ2 landings at 400 then 300 fpm → the second says "Smoothest landing in the
  BBJ2 so far"; the first, alone in its type, doesn't); `FlightMilestones.BestScore` (scores 80 then 90 → "Best score
  so far" on the second only); `FlightMilestones.AtMostThree` (an order check when all four could apply: arrival,
  smoothest, best, and nothing more); `FlightMilestones.UnmeasuredFlight` (no debrief → only the arrival milestone).
- [ ] **Step 2:** run; expected FAIL. **Step 3:** implement (one query per rule; "earlier" = `block_in_at` before
  this flight's). **Step 4:** run; expected PASS.
- [ ] **Step 5:** commit: `Milestones on the summary, worked out from the flights (D-261)`.

### Task 10: The settled money and what moved since dispatch

**Files:**
- Create: `src/settled_money.h/.cpp`
- Test: `tests/settled_money_test.cpp`

**Interfaces:**
- Consumes: `flightAcceptance` (`accepted_breakdown.h`), `settleAccepted` (`pricing.h`), `boardRows`, `ring`,
  `workingLines`, `boardValue` (`dispatch_report.h`), `FlightView`.
- Produces:
  - `struct SettledChange { std::string id; Cents delta = 0; std::string tag, why; };` — tag "+$30" / "−$60"; why
    "+$30 vs the dispatch report: 4 minutes longer than planned".
  - `std::vector<SettledChange> changesAtSettling(const Preview& accepted, long long plannedBlockS, int plannedFuelAddedLb, const Preview& settled, long long blockS, int fuelAddedLb);`
    — one per board id whose cents differ, the profit included (its why: "−$60 vs the dispatch report ($8,760)").
  - `struct SettledMoney { Preview money; bool workings = false; std::vector<SettledChange> changes; std::map<std::string, std::vector<std::string>> lines; };`
    — `money` holds the ledger's lines (with the re-worked rates when `workings`); `lines` each board id's working,
    or the one line "Settled before the dispatch report: no working kept." without workings.
  - `SettledMoney settledMoney(db::Database& db, const FlightView& f);`

- [ ] **Step 1: Write the failing tests:**
  - `SettledMoney.ReworkedEqualsLedger`: a flight accepted and settled through `settleFlight` in a test db →
    `workings` true and every line's cents equal the `FlightView`'s.
  - `SettledMoney.LongerBlockMovesCrew`: accepted at 1:44, flown 1:48 → changes for pilots ("+$30", why ends "4
    minutes longer than planned"), flight attendants and maintenance, and the profit ("−$60 vs the dispatch report
    ($8,760)" with the test's numbers); fares and the other lines have none.
  - `SettledMoney.MoreFuelAdded`: 600 lb more added than planned → the fuel change's why ends "600 lb more fuel added
    than planned".
  - `SettledMoney.BeforeDispatchHasNoWorkings`: a flight with no acceptance → `workings` false, no changes, each line's
    text is the "no working kept" line.
  - `SettledMoney.MismatchFallsBack`: an acceptance whose re-worked fuel differs from the ledger (edit the ledger row in
    the test) → `workings` false, no changes.
  - `SettledMoney.DeliveryLoss`: a delivery (no fares) → `ring(money).loss`, `boardRows` has no fares row, the profit
    change compares two losses ("−$1,240" style tag).
- [ ] **Step 2:** run; expected FAIL. **Step 3:** implement. The planned facts are the `flight_plan`'s `est_block_s`
  and `ramp_fuel_lb − fuel_on_record_lb`; the actual ones `blockS` and `fuel_out_lb − fuel_on_record_lb`; the fuel
  working's facts use `fuel_out_lb` as the fuel at block out and `locked = true`. **Step 4:** run; expected PASS.
- [ ] **Step 5:** commit: `The settled money with its workings and what moved since dispatch (D-235)`.

### Task 11: `FlightListModel::summary` grows the new parts

**Files:**
- Modify: `src/flight_list_model.h/.cpp`; `src/money_lines_qml.h/.cpp` if the board/ring conversion from
  `dispatch_model.cpp` is shared (move `boardRows`/`ring`/center conversion there rather than copy it)
- Test: `tests/qt/flight_list_model_test.cpp` (blocktime-qt-tests)

**Interfaces:**
- Consumes: Tasks 4–10.
- Produces — keys added to `summary(row)` (existing keys stay, so nothing else breaks until Task 12 drops their use):
  - `readouts`: `[{label, value, unit, sub, over}]`
  - `scoreCard`: `{measured, scoreText, scoreFraction (0–1), stars (int), sinkText "−562 fpm · 1.41 G", touchdownText}`
  - `progress`: `{hoursText, shareText, slotText, fromFraction, shareFraction, cashText "$5.21M", resultText "+$8,700", resultTone "income"|"loss"}`
  - `milestones`: `[string]`
  - `money`: `{rows: [{id, text, valueStart, tone, changed: true, tag}], ring: {loss, slices}, details: {id: {label, amountText, tone, lines, note}}, centers: {"": {label, value, sub, tone}, id: {...}}, hint}`
    — `hint`: "What you were paid and charged, as settled at block in. Lines marked in amber moved from the dispatch
    report. Click one to see why." (without changes: the first sentence and "Click a line to see how it was worked
    out.")
  - `debrief` gains: `breakdownText`, `averageText` ("Your last 10: 81 average ▲", from the averages already
    computed; "" with fewer than two scored flights), `countsText` ("12 passed · 1 missed · 1 not checked"),
    `stages: [{name, emptyText, checks: [{id, shortLabel, state, resultText, detail, rule}]}]` (six, in stage order;
    `resultText` "Passed · 4 s" / "Missed · 40 s off · −6" / "Not checked"; `emptyText` "Nothing scored in cruise"
    style for a stage without checks), `reviewMore` (the review's landing and ATC paragraphs, "" when none),
    `landing: {runwayText "RUNWAY 30L" or "", stars, pointsText, nextStarText, tiles: [{label, value, unit, over}],
    drawing: {hasSpot, pastThresholdFt, offCentrelineM, offCentrelineAvgM, aimFromFt, aimToFt, lengthFt, caption}}`
    — tiles SINK (over when the sink cost a star), G, BOUNCE ("none"/"1"/"2"), SPEED ("VREF +4", "—" without VREF),
    PITCH, BANK, WIND ("300/12", unit "3 kt cross").
  - `Q_INVOKABLE QVariantList trackRuns(int row) const;` → `[{band, path}]` (path: a list of `QGeoCoordinate`),
    `altitudeRuns` of the record's track; one "ground" run from origin to arrival without a track.

- [ ] **Step 1: Write the failing tests** on the seeded test airline the qt tests use: `FlightListModel.SummaryHasReadouts`,
  `…SummaryMoneyRowsCarryTags` (a settled-longer flight: the pilots row's tag "+$30"), `…SummaryOldFlightNoTags`,
  `…DebriefStagesHoldTheirChecks` (six stages; Cruise empty with its text; Climb holds speed_250, std, apu_off),
  `…DebriefLandingDrawingWithoutSpot` (hasSpot false, offCentrelineAvgM set), `…TrackRunsByBand`,
  `…UnmeasuredFlightScoreCard` (measured false).
- [ ] **Step 2:** run `ctest --preset debug -R FlightListModel`; expected FAIL. **Step 3:** implement. **Step 4:** run;
  expected PASS.
- [ ] **Step 5:** commit: `The summary map carries readouts, progress, settled money and the debrief's stages`.

### Task 12: The money card shared, and the summary restyled (QML)

**Files:**
- Create: `qml/MoneyCard.qml` (ring + board + working panel, lifted from `DispatchReport.qml`), `qml/WorkingPanel.qml`
  (the hint or the selected line, from `WorkingCard.qml`; `WorkingCard` keeps the dispatch buttons and uses it),
  `qml/SummaryMap.qml` (RouteMap with runs and the readouts over its corner), `qml/ScoreCard.qml` (summary size and
  debrief size), `qml/ProgressCard.qml`
- Modify: `qml/FlightSummary.qml` (the `Summary` board's layout), `qml/RouteMap.qml` (a `runs` property: one
  `MapPolyline` per run in `Theme.altitudeColours[band]`, the single line when `runs` is empty), `qml/FlipBoard.qml`
  (an optional tag after each row; `flipOnLoad` flips every row once at creation), `qml/DispatchReport.qml` (uses
  `MoneyCard`), `qml/Theme.qml` (altitude colours, the card sizes), `qml/YourFlightPage.qml`, `qml/FlightsPage.qml`
  (pass `trackRuns`; Your Flight sets `flipOnLoad: true`, Flights false), the CMake QML file list.

**Interfaces:**
- `MoneyCard { required property var rows; required property var slices; required property bool loss; required property string selectedId; required property var center; required property var selection; required property string hint; property int importCount; property bool imported: true; property bool flipOnLoad: false; signal picked(string id) }`
  — the dispatch report passes its model's values and calls `select`; the summary keeps `selectedId` in QML and reads
  `money.details[id]` / `money.centers[id]` (picking the selected id or the centre clears it, D-258).

- [ ] **Step 1:** lift `MoneyCard` and `WorkingPanel` out with no visual change; `--fly` + `--grab` of the dispatch
  report before and after: the same picture.
- [ ] **Step 2:** build the summary: header (label "FLIGHT SUMMARY · 25 NOV", title, airplane and parking line, Replay,
  Done for now, At Gate Turnaround and the end warning under them on Your Flight), the map row (map with runs and the
  three readouts; the 360 px column with the score card and the progress card), the money card. Below 1,500 px of
  width the side column goes under the map (Flights is narrower than Your Flight).
- [ ] **Step 3:** `qmllint` clean; `--demo --grab` pictures of Your Flight's summary and of Flights (a flight with an
  acceptance and one without) at 1920×1010, saved under `debug/screenshots/` (not committed).
- [ ] **Step 4:** commit: `The Flight Summary restyled: map, score, progress and the settled money (D-235)`.

### Task 13: The debrief page (QML)

**Files:**
- Create: `qml/DebriefPage.qml` (replaces `DebriefPanel.qml`, which is deleted along with `CheckList.qml` if nothing
  else uses it), `qml/ReviewCard.qml`, `qml/ChecksCard.qml`, `qml/RunwayDrawing.qml`, `qml/LandingCard.qml`
- Modify: `qml/FlightSummary.qml` (the Debrief → button swaps the summary for `DebriefPage` in place; ← Summary
  swaps back), `qml/Theme.qml`, the CMake QML file list

- [ ] **Step 1:** the header (← Summary, "DEBRIEF · 25 NOV", the title, Replay); the score card at debrief size with
  `breakdownText` and `averageText`; the review card: `review.summary` as prose with a "…more" link appending
  `reviewMore` in place ("less" folds it; no link when `reviewMore` is ""), the work-on items as amber chips ("To work
  on 1"…), and today's states kept (Writing…, no key, failed with Retry).
- [ ] **Step 2:** the checks card: the six-stage bar in the header's stage colours, each stage's checks as `Lamp`s
  (green passed, red missed, dark not checked; never flashing) with their short names, the `countsText` line, and the
  detail panel on the right (`shortLabel`, `resultText`, `detail` and `rule`) for the clicked lamp.
- [ ] **Step 3:** the landing card: "THE LANDING · RUNWAY 30L", stars, points; `RunwayDrawing` (threshold bars, the
  aim-point zone between `aimFromFt` and `aimToFt`, the centreline, the touchdown dot at its distance and offset, its
  caption); without a spot, the dot on the threshold line greyed with "distance not measured on this flight" and the
  offset from `offCentrelineAvgM`; the tiles and `nextStarText`.
- [ ] **Step 4:** `qmllint` clean; `--demo --grab` of the debrief on Flights for the newest measured flight; click
  nothing that writes. Pictures under `debug/screenshots/`.
- [ ] **Step 5:** commit: `The debrief page: score working, review with more, lamps under the stages, the landing (D-235)`.

### Task 14: Docs, version, review

**Files:**
- Modify: `CMakeLists.txt` (0.20.0), `docs/dispatch.md` ("As built (milestone 17)"), `docs/debrief.md` §6,
  `docs/design.md` §13.7 if it still describes the old summary, `docs/roadmap.md` (milestone 17 built), `README.md` if
  any step changed, `docs/progress.md`

- [ ] **Step 1:** bump the version; build debug and `x64-release` with no warnings; run both test suites; `qmllint`.
- [ ] **Step 2:** `blocktime-debrief` on Dave's last settled flight still prints the same score as before (stored
  measurements unchanged).
- [ ] **Step 3:** `superpowers:requesting-code-review` on the milestone's diff, then `receiving-code-review` and one fix
  pass, with tests that fail first for any bug found.
- [ ] **Step 4:** the progress entry, with "on your next flight you should see":
  1. BlockTime 0.20.0 migrates (backup `before-schema-14`).
  2. Before the flight, at the gate: `events\between` has an `airport_thresholds` line for the origin. Its runway ends
     with a displaced threshold (check the airport diagram) show a non-zero `length_m` with `enable` non-zero, and the
     others 0. If every value is 0, or they sit on the wrong end, tell Claude (the order assumption in Task 2).
  3. After landing: `landing_runway` has `touchdown_past_threshold_m` and `touchdown_off_centreline_m`.
  4. Settle Up: the summary's map shows the track in red, yellow, green and blue; BLOCK and FUEL USED against the plan;
     the score card's line ("Firm, 1.8 m left of the centreline, 1,180 ft past the threshold"); the hours bar and cash;
     the board flips in once; rows that moved carry amber tags and their working says why.
  5. Debrief →: the score's working, the review with "…more", the lamps under the six stages (click one), the landing
     drawn with the touchdown in or out of the 1,000–2,000 ft zone.
- [ ] **Step 5:** commit and push `main` once Dave closes the milestone (D-121).
