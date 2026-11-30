# Milestone 17b — Fixes from the first flights on 0.20.0 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** fix what Dave's three flights of 2026-11-29 on 0.20.0 showed and build his requests from them: the
dispatch report's cards and board, the header's TOC / step / TOD ticks that move to where they happened, flat gauges
and LED-bar lamps, the runway sent to SimBrief, the ATC card's missed altitudes, the transition level, the MCP windows
and modes in the log, the wind on final, a debrief that praises autoland, the 777-300ER's three classes, plus three
bugs found in the logs (displaced thresholds, GSX catering, the summary map) and a blank ARR GATE.

**Architecture:** logic in `blocktime-core` with GoogleTest tests: a new `route_marks` module (planned and flown TOC,
steps and TOD as route shares), a new `autopilot_panel` module (the MCP's windows and modes, written once settled),
the runway pick in `sayintentions` / `departure_conditions`, and fixes in `runway_match`, `gsx_timeline`,
`atc_instructions`, `inflight_readouts`, `dispatch_report` and `debrief_review`. The recorder gains two telemetry
SimVars and one event. QML only draws; the gauge and lamp looks wait on Dave's pick from two HTML mockups.

**Tech Stack:** C++20 (MSVC), nlohmann/json, SQLite (no migration in this plan), SimConnect (MSFS 2020 SDK), the PMDG
NG3 and 777X SDK headers, GoogleTest, Qt 6 / QML.

**Spec:** this plan, which stands on its own. It merges two draft fix plans written on 2026-11-29 (Claude Code's
findings F1–F8 and requests R1–R16, with Dave's answers while planning, and the three log bugs L2–L4 from a second
tool's draft), as Dave chose that day ("I'll take all of your recommendations"). The tags F/R/L in task titles are the
drafts' numbers, kept for the commit history. Specs updated as each task lands: `docs/dashboard.md`,
`docs/dispatch.md`, `docs/debrief.md`, `docs/recorder.md`, `docs/fleet.md`.

The flights (Dave's event logs in `%LOCALAPPDATA%\BlockTime\events\flights\`; never deleted, D-224):

| # | Log file | Airplane | Route | GSX | DB flight |
|---|----------|----------|-------|-----|-----------|
| A | `flight-2026-11-29T161824Z-p1.jsonl` | 737-800 N781CR | KSAN → MMSD | full | 10 |
| B | `flight-2026-11-29T200835Z-p1.jsonl` | 777-300ER N771CR | KMEM → KTPA | full | 11 |
| C | `flight-2026-11-29T223720Z-p1.jsonl` | 777-300ER N771CR | KTPA → MMUN (turnaround) | none | 12 |

Stored OFPs: `flight_plan.ofp_json` in `%LOCALAPPDATA%\BlockTime\blocktime.db` (read it read-only:
`sqlite3 "file:blocktime.db?mode=ro"`). Flight 10's `general.stepclimb_string` is `KSAN/0350/LTO/0170` (a planned
step *down* at LTO); flight 12's is `KTPA/0320` (no steps), and its navlog has the fix `CIGAR` in cruise.

## Global Constraints

- QML only displays (CLAUDE.md): every text, share, mode word and rule comes from C++ with tests.
- Every colour, size and duration in `qml/Theme.qml` (D-054); dark only; no new continuous animation (the lamp
  flash, D-195, and the needle glide, D-205, stay as they are).
- Every QML file keeps the GPL header, `import BlockTime`, `pragma ComponentBehavior: Bound` and `required`
  delegate properties; `blocktime-app_qmllint` reports only ReplayBar's old info line.
- No warnings at `/W4 /permissive- /utf-8`; `x64-debug` and `x64-release` both build and pass `ctest` (Dave runs the
  release build).
- No schema change and no migration: the database stays at `user_version` 14. Stored history (flights, ledger,
  `flight_cabin`) is never rewritten (D-160).
- The event log only gains: the telemetry line gets two fields, and there is one new event, `autopilot_panel`. Old
  logs without them still read (replay, debrief, settling).
- Never invent sim behaviour (CLAUDE.md, D-174): the MCP fields and the wind in telemetry are read for the first time
  here. List them under "Unverified" in `docs/progress.md` until Dave's next flight confirms them.
- Version 0.21.0 (`project(blocktime VERSION 0.21.0 …)` in `CMakeLists.txt`): a "b" milestone gets its own minor
  version, as 15b and 16b did.
- Minus signs in user-facing text are U+2212 (`−`).
- Secrets: the probe script (Task 19) reads the SayIntentions keys from `settings.json` and never prints them.

## Decisions (logged while planning, in `docs/decisions.md`)

D-266 to D-279 are written there in full. In short:

- **D-266** displaced thresholds from `LENGTH` alone (amends D-262). **D-267** wind in the telemetry line.
- **D-268** the debrief: autopilot and autoland praised, the wind on final, ATC's wind vs the sim's is never a fault.
- **D-269** (Dave) the 777-300ER Standard is 12 / 42 / 316; N771CR is fixed with a one-off SQL Dave runs; the holds
  stay as they are.
- **D-270** (Dave) the runway sent to SimBrief: the spoken ATIS's runways, then the most headwind.
- **D-271** (Dave) flat steam gauges and the plan's fuel as a solid green line. **D-272** (Dave) lamps as LED bars,
  the debrief's too (supersedes D-179's lamp look). The details of both come from the mockup picks.
- **D-273** TOC and step ticks; all ticks move to where they happened and turn green.
- **D-274** the board's short labels, and GRD CREW under CABIN CREW. **D-275** the summary fills a tall window.
- **D-276** the `autopilot_panel` event. **D-277** the seat-belt announcement, built only after Dave's probe.
- **D-278** (Claude, Proposed) the calls in this plan, listed below.
- **D-279** (Dave) every plan uses writing-plans' task format (CLAUDE.md).

## Calls made in this plan (D-278, Proposed, for Dave)

- **GSX:** a service that goes `requested` → `completed` with no `performing` is recorded from the request to the
  completion. Only `completed` closes it, not `available`, since `available` is also the idle state.
- **ARR GATE:** when SayIntentions' gate matches no sim stand (`gate` empty, `si_gate` set), the readout shows SI's
  gate. "Terminal 2 Gate 18" shows as "18". The log's `gate` field keeps its meaning (the matched stand).
- **The runway pick:** a runway's heading is its number × 10 (magnetic), against the METAR's true wind. The difference
  is small at Dave's airports and not worth a variation table. Calm or variable wind, or a tie, gives the first
  candidate. Gusts are ignored. There's no runway-length filter (happy path, D-099).
- **Transition texts:** the arrival's aside is "SET AT FL195" and the departure's is "STD AT 18,000". Without the
  plan's value, they stay as today.
- **The board:** `handling` joins the ring's crew family, with a fourth purple shade, so GRD CREW sits with the crew
  lines on the board and the ring. The ledger and the Money page keep "Ground handling".
- **Steps:** only planned climbs get a step tick (`KSAN/0350/LTO/0170`'s step down is ignored). A planned step that
  isn't flown by the start of descent disappears. A flown step is a climb of at least 1,000 ft from the cruise level;
  its tick goes where the climb left the old level. An unplanned step (ATC's climb) gets a green tick too.
- **After a restart mid-flight** (or a re-opened replay) the ticks start again at the plan's places. A tick that
  already went green may be white again until the next phase change. That's acceptable under D-174's tolerance.
- **Settled MCP values** are written after 3 s unchanged. Mode words come from the MCP switch lights. On the 777, HDG
  SEL and TRK SEL have no light, so the lateral word is empty when no lateral light is lit.
- **The R13 build waits for the probe:** this milestone ships only the probe script.

## Still open for Dave (defaults taken; the builder doesn't wait on them)

1. **R10:** "Handling" stays "Ground handling" on the working panel and the Money page (only the board says GRD CREW).
2. **R11:** "scroll automatically" read as "a scrollbar when needed".
3. **F8:** at MMUN, was Gate 15 Dave's choice, or is SI's "Terminal 2 Gate 18" the same stand?
4. **The mockup picks** (Task 1): Tasks 17 and 18 wait for them.
5. **The R13 probe** on the next flight (Task 19 gives the steps).

## Review Focus

1. **A flight whose plan has no TOC, TOD or `stepclimb_string`** (an old OFP, a short hop, no plan at all): the header
   draws only the ticks it has, never at share 0. Tests in Tasks 10 and 11.
2. **Climb and descend words that aren't instructions:** the pilot's readback "climbing through 18,000 for FL310", and
   a cabin message that says "climb". Neither may set ALTITUDE. Tests in Task 4.
3. **An ATIS that names no runways, a calm wind, or a getWX error:** the pick falls back to SI's fields, then to ""
   (SimBrief chooses), and never throws. Tests in Task 5.
4. **Knob spins and blank windows:** a heading changing every 100 ms for 10 s writes one `autopilot_panel` line, and a
   blank IAS or V/S window logs `null`, not 0. Tests in Task 14.
5. **Old logs** (no telemetry wind, no `autopilot_panel`): the debrief's request leaves out the wind-on-final line and
   the MCP lines, and the replay still reads the telemetry. Tests in Tasks 12 and 13.

---

### Task 1: Mockups for the gauges and the lamps (stop for Dave)

**Files:**
- Create: `docs/mockups/m17b-gauges.html`, `docs/mockups/m17b-lamps.html` (single files, inline CSS/SVG, no network)

The gauges mockup shows the four steam gauges with the values from Dave's screenshot (288 kt M.78, 26,900 ft,
−1,500 fpm, 22,310 lb) in three versions: the ring at 1.5, 2 and 3 px (`#9AA3AF`), each with the face enlarged into
the old bezel or kept at today's size. Every version has no glare and no metal bezel, keeps the hub, and draws the
fuel gauge's plan mark as a solid green line drawn like a major tick (length 13, width 2.2 on the 220 face, the
Theme's good green `#22C55E`).

The lamps mockup shows the strip's seven lamps (BEACON red, STROBE white, LANDING white, SEAT BELTS amber, APU amber,
ALT STD green, GEAR DN green), each lit, off and flashing (1 s / 1 s), as a horizontal bar with rounded ends and a soft
glow when lit. It shows bar sizes 34×7, 40×9 and 30×6 and two off greys (`#434C59`, `#3A414C`), plus a debrief stage
with three lamps under it at the row size.

- [ ] **Step 1:** write both files and open each in the browser pane to check they render.
- [ ] **Step 2:** commit: `Mockups for the flat gauges and the LED-bar lamps (D-271, D-272)`.
- [ ] **Step 3: STOP.** Ask Dave to pick a ring width, a face size, a bar size and an off grey. Carry on with Tasks
  2–16 and 19 while waiting. Tasks 17 and 18 start only after his answer.

### Task 2: Displaced thresholds from LENGTH (F1)

Every `airport_thresholds` line has `"enable": 0`, including KSAN 27 (551 m) and KSAN 9 (311 m), so
`displacedThresholdM` returns 0 everywhere. No stored landing is wrong: MMSD, KTPA and MMUN have no displaced
thresholds.

**Files:**
- Modify: `src/runway_match.cpp:130-134` (`displacedThresholdM`), its comment in `src/runway_match.h`
- Test: `tests/runway_match_test.cpp`
- Docs: `docs/notes/msfs-observed-behaviour.md` (ENABLE reads 0 on the PAVEMENT records of 8 airports, KSAN and
  KABQ included; LENGTH is right), `docs/recorder.md` (the rule), `docs/debrief.md` §3

**Interfaces:**
- Produces: `std::optional<double> displacedThresholdM(const Runway&, bool primaryEnd)`. It's nullopt when not read,
  otherwise `std::max(0.0, lengthM)`, whatever `enable` says.

- [ ] **Step 1: Write the failing test.** `RunwayMatch.DisplacedThresholdIgnoresEnable`: a runway whose secondary
  threshold is `{551.0, 0}` gives `551.0`, and a primary of `{0.0, 0}` gives `0.0`. Update any existing test that
  expects 0 for `enable == 0` with a length.
- [ ] **Step 2:** `ctest --preset x64-debug -R RunwayMatch`. Expected: FAIL.
- [ ] **Step 3:** implement, then update the notes and the specs.
- [ ] **Step 4:** `ctest --preset x64-debug -R "RunwayMatch|DebriefMeasure"`. Expected: PASS.
- [ ] **Step 5:** commit: `Displaced thresholds from LENGTH: ENABLE reads 0 in MSFS 2020 (D-266)`.

### Task 3: A GSX service completed without "performing" (L2)

Flight A's catering went `requested` (16:19:03) → `completed` (16:27:58) → `available` → `bypassed`, and
`GsxTimeline::onService` only starts a span on `performing`, so catering was dropped.

**Files:**
- Modify: `src/gsx_timeline.h` (a private `std::map<std::string, std::string> requestedAt_`), `src/gsx_timeline.cpp`
- Test: `tests/gsx_timeline_test.cpp`
- Docs: `docs/recorder.md` (the GSX services' spans)

**Interfaces:**
- Produces: no new public API. `nextLeg()` / `arrival()` may now hold a span with `running == false` that never ran.

The rules: `requested` stores the time for that service. `performing` clears it (and works as today). `completed` with
no running span and a stored request pushes `ServiceSpan{service, requestedIso, iso, false}` and clears the entry.
`bypassed`, `not_available` and `block_out` clear the entries. Deboarding keeps its after-block-in guard.

- [ ] **Step 1: Write the failing tests.** `GsxTimeline.CompletedWithoutPerformingStartsAtTheRequest`: Flight A's
  four catering states give one catering span, `16:19:03.066Z`–`16:27:58.426Z`, and the later `bypassed` leaves it
  alone. `GsxTimeline.RequestedThenBypassedLeavesNoSpan`. `GsxTimeline.AvailableAfterARequestIsNotACompletion`
  (`requested` then `available` gives no span).
- [ ] **Step 2:** `ctest --preset x64-debug -R GsxTimeline`. Expected: FAIL.
- [ ] **Step 3:** implement.
- [ ] **Step 4:** `ctest --preset x64-debug -R "GsxTimeline|GsxWatcher|FlightSettlement"`. Expected: PASS.
- [ ] **Step 5:** commit: `GSX: a service completed without performing counts from its request (D-278)`.

### Task 4: The ATC card's missed altitudes (R14)

**Files:**
- Modify: `src/atc_instructions.cpp:101-103` (`kMaintain`), the `kVia` branch at about line 148
- Test: `tests/atc_instructions_test.cpp`

**Interfaces:**
- `kMaintain` becomes
  `\b(?:climb|descend)(?: and maintain| maintain| to| altitude)* (flight level |FL ?)?([\d,]+)(?: feet)?( until established)?`,
  case-insensitive. Its outputs stay the same: `altitudeText(...)` and the aside "UNTIL ESTABLISHED".
- New `kViaAltitude`: `\b(?:climb|descend) via [^,]+,?\s+(?:to|maintain) ([\d,]+)`. When it matches, the kVia
  branch's ALTITUDE change gets the aside `"TO " + m[1]`.

- [ ] **Step 1: Write the failing tests** with ATC's exact sentences from the logs:
  - "Turn right heading 240, descend altitude 3,000 feet, vectors for the ILS-Z runway 12R approach" gives ALTITUDE
    "3,000" and HEADING "240".
  - "descend altitude 1,300 feet until established on the localizer" gives ALTITUDE "1,300", aside "UNTIL
    ESTABLISHED".
  - "Scepter-one-two-eight-zero, Mazatlan Control, Hola, climb FL350" gives ALTITUDE "FL350".
  - "Descend via NOSA1B, to 3,000 into Cancun" gives ALTITUDE "DESCEND VIA NOSA1B", aside "TO 3,000".
  - These must not change: "climb and maintain FL240", "descend and maintain 5,000 until established", and "Descend
    via SILCN6, TROXX transition into San Jose".
  - Review Focus 2: "Good morning, climbing through 18,000 for FL310" sets no ALTITUDE, and neither does "the crew
    will be up and about once it goes off" after "climb".
- [ ] **Step 2:** `ctest --preset x64-debug -R "AtcInstructions|AtcCard"`. Expected: the new cases FAIL.
- [ ] **Step 3:** implement.
- [ ] **Step 4:** `ctest --preset x64-debug -R "AtcInstructions|AtcCard"`. Expected: PASS.
- [ ] **Step 5:** commit: `ATC card: "descend altitude N feet", "climb FLnnn" and the altitude after a via (R14)`.

### Task 5: The runway sent to SimBrief: the spoken ATIS, then the wind (R3)

At KMEM, SI's `active_runways_departing` ("36L,36R,27") ran one ATIS ahead of the spoken Bravo ("DPTG RWY 27"), and
`firstOf` took 36L with the wind 250 at 16 gusting 31.

**Files:**
- Modify: `src/departure_conditions.h/.cpp` (the ATIS text parser), `src/sayintentions.h/.cpp` (`runwayFor`, the pick)
- Test: `tests/departure_conditions_test.cpp` (`DepartureConditions.*`), `tests/atis_test.cpp` (the getWX tests,
  suite `SayIntentions`)
- Docs: `docs/notes/sayintentions-api.md` (the fields run ahead of the spoken text), `docs/dispatch.md` or
  `docs/design.md` wherever the runway choice (D-105) is described

**Interfaces:**
- `enum class RunwayUse { Departing, Arriving };`
- `std::vector<std::string> atisRunwaysInUse(std::string_view atisText, RunwayUse use);` in `departure_conditions.h`.
  It reads "ARVG AND DPTG RWY(S) …", "ARVG RWY(S) …" and "DPTG RWY(S) …" (lists like "36L, 36R, 27"), normalized with
  `normalizeRunway`. "ARVG AND DPTG" counts for both uses.
- `std::string pickRunway(const std::vector<std::string>& candidates, const std::optional<Wind>& wind);` in
  `sayintentions.h`. It returns the candidate with the most headwind (`speedKt × cos(wind − number × 10)`). With no
  wind, a calm or variable wind, or a tie, it returns the first. With no candidates it returns "".
- `runwayFor` builds candidates from `atisRunwaysInUse(field(a, "atis"), use)`, then from SI's list field split on
  commas, then from `active_runway`, and returns `pickRunway(candidates, metarWind(field(a, "metar")))`.

- [ ] **Step 1: Write the failing tests.** `atisRunwaysInUse` on every runway phrase in Dave's logs:
  - KSAN "ARVG AND DPTG RWY 27" gives {27} for both uses.
  - KMEM B "ARVG RWYS 36C, 27. DPTG RWY 27" gives departing {27} and arriving {36C, 27}.
  - KMEM C "DPTG RWYS 36L, 36R, 27" gives {36L, 36R, 27}.
  - KTPA Q "ARVG RWYS 1L, 10 … DPTG RWYS 1L, 1R, 10" gives departing {01L, 01R, 10}.
  - KSLC M "ARVG AND DPTG RWYS 16L, 16R, 17" and KLAS F "DPTG RWYS 26R, 19L, 19R".
  - KPDX N "ARVG AND DPTG RWYS 10R, 10L, 3" gives {10R, 10L, 03}.
  - MMUN K "ARVG AND DPTG RWYS 12R, 12L".
  - Text with no phrase gives {}.

  `pickRunway`:
  - {36L, 36R, 27} with 250/16G31 gives "27".
  - {36L, 36R, 27} with 260/14 gives "27".
  - {30L, 30R} calm gives "30L".
  - {} gives "".

  `parseAtisRunways` with a getWX body holding KMEM Bravo's text and Charlie's SI fields gives origin "27".
  Review Focus 3: a body with no text and no fields gives ""; a body that isn't JSON gives "".
- [ ] **Step 2:** `ctest --preset x64-debug -R "DepartureConditions|SayIntentions"`. Expected: FAIL.
- [ ] **Step 3:** implement.
- [ ] **Step 4:** `ctest --preset x64-debug -R "DepartureConditions|SayIntentions|Atis|DispatchModel"`. Expected:
  PASS.
- [ ] **Step 5:** commit: `SimBrief's runway from the spoken ATIS, then the most headwind (D-270)`.

### Task 6: In-flight readouts: the transition level and SI's gate (R15, L4)

**Files:**
- Modify: `src/inflight_readouts.h` (`InFlightFacts` gains `int originTransitionAltitudeFt = 0,
  destinationTransitionLevelFt = 0;`), `src/inflight_readouts.cpp:106,113,128,240`, `src/inflight_model.cpp:194` (the
  gate) and where `f.plan` is filled (about line 361: the two values from `flight_.plan`, 0 without one)
- Test: `tests/inflight_readouts_test.cpp`, `tests/qt_models_test.cpp` (InFlightModel)
- Docs: `docs/dashboard.md` (the altimeter asides, ARR GATE)

**Interfaces:**
- `std::string transitionLevelText(int levelFt)`: 19500 gives "FL195", 0 gives "".
- The asides: DEST ALTIMETER and the arrival's ALTIMETER say "SET AT FL195" (when the level is known, otherwise "SET
  AT TL" as today). The departure's ALTIMETER says "STD AT 18,000" (when the altitude is known, otherwise no aside).
- `gateReadoutText`: "Gate 4" gives "4" (as today). "Terminal 2 Gate 18" gives "18" (the text after the last
  "Gate "). Other spots stay as they are.
- `InFlightModel` on `arrival_gate`: `gate_ = gate.empty() ? si_gate : gate`.

- [ ] **Step 1: Write the failing tests.** `InFlightReadouts.ArrivalAltimeterNamesTheLevel` (19,500 gives "SET AT
  FL195"; 0 gives "SET AT TL"); `InFlightReadouts.DepartureAltimeterNamesTheAltitude` ("STD AT 18,000");
  `InFlightReadouts.GateFromATerminalName` ("Terminal 2 Gate 18" gives "18"); `InFlightModel.ArrGateFallsBackToSiGate`
  (Flight C's `arrival_gate` line: `gate` "", `si_gate` "Terminal 2 Gate 18", so ARR GATE reads "18").
- [ ] **Step 2:** `ctest --preset x64-debug -R "InFlightReadouts|InFlightModel"`. Expected: FAIL.
- [ ] **Step 3:** implement.
- [ ] **Step 4:** `ctest --preset x64-debug -R "InFlightReadouts|InFlightModel"`. Expected: PASS.
- [ ] **Step 5:** commit: `Readouts: the transition level by name, and SI's gate when no stand matched (D-278)`.

### Task 7: The board's labels, GRD CREW's place and the ring (R10, core)

**Files:**
- Modify: `src/dispatch_report.h/.cpp` (`boardLabel`, `boardRows`, `ring`, `ringFamily`), `qml/Theme.qml:289`
  (`ringCrew` gets a fourth shade, `#DDD6FE`)
- Test: `tests/dispatch_report_test.cpp`
- Docs: `docs/dispatch.md` (the board's labels and order)

**Interfaces:**
- `boardLabel`'s short labels: `economy_fares` "Eco fares", `business_fares` "Bus fares", `first_fares` "1st fares",
  `atc` "ATC fees", `maintenance` "Maint fees", `handling` "Grd crew". The others stay as they are.
- `std::vector<MoneyLine> boardOrder(const std::vector<MoneyLine>& costs)`: `handling` moves to just after
  `flight_attendants` when both are there, and nothing else moves. `boardRows` and `ring` both use it. The `Preview`,
  pricing and the ledger are untouched.
- `ringFamily("handling")` returns "crew".

- [ ] **Step 1: Write the failing tests.**
  - `DispatchReport.ShortBoardLabels`: the six labels, upper-cased by `boardText`.
  - `DispatchReport.GroundCrewUnderCabinCrew`: in a 737 preview, the row after "CABIN CREW" is "GRD CREW", and the
    ring's slice order matches.
  - `DispatchReport.EveryLabelFitsTwentyTiles`: every category in `ledger_category`, as `boardText` with value
    "+$199,995" for income or "$99,995" for a cost, keeps the whole label and one blank. It fails today on "ECONOMY
    FARES".
  - `DispatchReport.HandlingIsCrew`.
- [ ] **Step 2:** `ctest --preset x64-debug -R DispatchReport`. Expected: FAIL.
- [ ] **Step 3:** implement.
- [ ] **Step 4:** `ctest --preset x64-debug -R "DispatchReport|FlightSummary"`. Expected: PASS.
- [ ] **Step 5:** commit: `Board: short labels, GRD CREW under CABIN CREW, handling in the crew colours (D-274)`.

### Task 8: The board's numbers appear only as each row's flip ends (R10, QML)

`FlipBoard.qml:68-70`: `settled()` is true while `tick < 0`, and a row waiting its turn has a negative tick, so it
shows its final text before it flips. Also `startFlips` runs through `Qt.callLater`, so the new rows paint once,
settled, first.

**Files:**
- Modify: `qml/FlipBoard.qml`

**Interfaces:**
- `FlipBoardRow` gets `property string state: "settled"` (`"pending" | "flipping" | "settled"`) in place of the `-1`
  sentinel. A row whose `modelData.changed` is true is `"pending"` from the moment the rows arrive, if the board
  is flipping this import: set it in the delegate's `Component.onCompleted` / on `importCount` change, synchronously,
  not through `callLater`. With `flipOnLoad`, every row starts pending.
- Pending: every tile blank (`" "`), labels in `Theme.tileWaiting`. Flipping: `tick` counts from
  `-order * Theme.flapRowDelay`, tiles stay blank while `tick < 0`, then tile `c` flaps and shows its final character
  from `tick >= c * Theme.flapColumnDelay`. Settled: the final text. The tag shows only when settled.

- [ ] **Step 1:** implement.
- [ ] **Step 2:** `cmake --build --preset x64-debug --target blocktime-app_qmllint`. Expected: only ReplayBar's info
  line.
- [ ] **Step 3:** check it: `--grab` three pictures of the dispatch report on a scratch planned flight (`--fly
  N781CR`), taken mid-import, as Theme's timings allow, or by temporarily slowing `flapTickMs` in a scratch build. No
  row ahead of its turn may show a number. Also check the summary's flip-in on Flights (`flipOnLoad`).
- [ ] **Step 4:** commit: `Board: rows wait blank and each tile shows its character only when its flip ends (R10)`.

### Task 9: Layout: dispatch cards, the pill gap, the summary's height, the map's fit (R1, R4, R11, L3)

**Files:**
- Modify: `qml/DispatchReport.qml:122-134` (both cards `Layout.fillHeight: true`; drop `Layout.alignment:
  Qt.AlignTop`), `qml/LoadCard.qml` and `qml/PlanCard.qml` (a last child `Item { Layout.fillHeight: true }`, so each
  card's content stays at the top). Don't change `Card.qml`: `EventFeed` relies on its body filling.
- Modify: `qml/Theme.qml` (`pillTopGap: 7`), `qml/FlightHeader.qml:398` (`Layout.topMargin: Theme.pillTopGap`). If the
  pill row then clips, raise `headerTopHeight` by 3.
- Modify: `qml/YourFlightPage.qml:161-187`. The summary's Loader gets `Layout.fillHeight: true` and
  `Layout.minimumHeight: Theme.summaryHeight` in place of `Layout.preferredHeight`, and the filler item under it
  becomes `visible: !page.devMode && !page.showSummary`.
- Modify: `qml/RouteMap.qml:42-65`. `fitTrack()` returns early unless `map && map.mapReady && width > 0 && height >
  0`, and it's also called from `map.onMapReadyChanged`, `onWidthChanged` and `onHeightChanged`.
- Docs: `docs/dispatch.md` (the cards), `docs/dashboard.md` (the pill gap), D-275 in `docs/design.md` if the 1080p
  rule (D-248) is described there

- [ ] **Step 1:** implement.
- [ ] **Step 2:** qmllint as in Task 8, `ctest --preset x64-debug`. Expected: PASS.
- [ ] **Step 3:** check it with `--grab`:
  - The dispatch report on `--fly N781CR` and `--fly N771CR`: LOAD and PLAN the same height, LOAD's content at the top.
  - The header in `--demo`: the pill 3 px lower than today.
  - Your Flight's summary at 1920×1010 (as today) and 3840×2050 (it fills the height).
  - Flights' summary of flight 11 (KMEM → KTPA): the map frames KMEM–KTPA, not San Diego. If the grab doesn't show
    the San Diego bug before the change, keep the guard anyway (it can't hurt) and say so in progress.md.
- [ ] **Step 4:** commit: `Equal dispatch cards, the pill 3 px lower, a full-height summary, the map fits once sized`.

### Task 10: Route marks in core: planned and flown TOC, steps and TOD (R7, R8)

**Files:**
- Create: `src/route_marks.h`, `src/route_marks.cpp` (add to `blocktime-core` in `CMakeLists.txt`)
- Modify: `src/plan_brief.h/.cpp` (`std::string stepClimbs;  // general.stepclimb_string`)
- Create: `tests/route_marks_test.cpp` (add to `blocktime-tests`), `tests/data/ofp-ktpa-mmun-navlog.json` (flight 12's
  stored OFP cut to `general.stepclimb_string`, `general.initial_altitude` and the navlog fixes' `ident`, `type`,
  `stage`, `altitude_feet`, `pos_lat`, `pos_long`, `distance`, `time_total`, `fuel_plan_onboard`, `ind_airspeed`, in the
  shape `parsePlanFixes` reads; note it in `tests/data/README.md`)
- Test: `tests/plan_brief_test.cpp`

**Interfaces:**
- `struct PlannedStep { std::string fix; int altitudeFt = 0; };`
- `std::vector<PlannedStep> parseStepClimbs(std::string_view stepclimbString);`: "KTPA/0320/CIGAR/0340" gives
  {{"CIGAR", 34000}}. It returns climbs only, each above the level before it, so "KSAN/0350/LTO/0170" gives {}.
  "KTPA/0320" and "" give {}.
- `enum class MarkKind { Toc, Step, Tod };`
  `struct RouteMark { MarkKind kind; double share; bool reached; };`
- `class RouteMarks`:
  - `RouteMarks(std::optional<double> tocShare, std::vector<double> stepShares, std::optional<double> todShare);` takes
    the plan's shares, in route order.
  - `void onPhase(std::string_view phase, double share, double altitudeFt);`. "cruise" marks TOC reached at `share` and
    sets the cruise level to `altitudeFt` rounded to 1,000. "descent" marks TOD reached at `share` and drops the
    planned steps not yet reached. A TOC or TOD reached without a planned one is added.
  - `void onCruiseSample(double share, double altitudeFt, double verticalSpeedFpm);`. While the altitude is within
    200 ft of the level, it remembers `share` as where the level was left. At level + 1,000 ft or more, and not
    already changing level, it marks a step at the remembered share: the first unreached planned step goes there,
    reached, or else a new reached step is added. Then it waits for 30 samples of |V/S| < 300 fpm and takes the new
    level (rounded to 1,000). Going down 1,000 ft or more changes the level the same way, with no mark.
  - `std::vector<RouteMark> marks() const;`: TOC, then steps, then TOD, each by share.

- [ ] **Step 1: Write the failing tests.**
  - `RouteMarks.ParsesStepClimbs` (the three strings above).
  - `PlanBrief.ReadsStepClimbs` (the fixture gives "KTPA/0320").
  - `RouteMarks.PlannedPlacesUntilReached`.
  - `RouteMarks.TocMovesToCruise` (planned 0.20, cruise at 0.17, so TOC is at 0.17 and reached).
  - `RouteMarks.TodMovesToDescent`.
  - `RouteMarks.PlannedStepFlown`: a planned step at 0.50 and a climb from FL320 that leaves the level at share 0.46
    and passes FL330 give a step at 0.46, reached.
  - `RouteMarks.UnplannedStepAdded`.
  - `RouteMarks.OneStepForOneClimb`: FL320 to FL360 in one climb gives one step, not four.
  - `RouteMarks.StepDownMakesNoMark`.
  - `RouteMarks.UnflownStepDropsAtDescent`.
  - Review Focus 1: `RouteMarks.NoPlanNoTicks` (no shares and no events gives {}; a "cruise" event alone gives a
    reached TOC).
- [ ] **Step 2:** `ctest --preset x64-debug -R "RouteMarks|PlanBrief"`. Expected: FAIL (doesn't compile).
- [ ] **Step 3:** implement.
- [ ] **Step 4:** `ctest --preset x64-debug -R "RouteMarks|PlanBrief"`. Expected: PASS.
- [ ] **Step 5:** commit: `Route marks: planned and flown TOC, step climbs and TOD as route shares (D-273)`.

### Task 11: The marks on the header's route line (R7, R8)

**Files:**
- Modify: `src/dashboard_header.h/.cpp`. `Q_PROPERTY(QVariantList routeMarks READ routeMarks NOTIFY changed)`
  replaces `todShare`. A `blocktime::RouteMarks marks_` is built in `refreshFlight` from
  `timeline_.fixNm("TOC" / "TOD")` and each `parseStepClimbs(flight_->brief->stepClimbs)` fix's `fixNm`, divided by
  `progress_.totalNm()` (a fix that isn't found is skipped). It's reset with the flight (and in `resetFlight`).
  `onFlightEvent("phase_changed")` calls `marks_.onPhase(phase, progress_.share(), alt_ft)` and remembers the phase.
  `onSample` in cruise calls `marks_.onCruiseSample(share, s.altitudeFt, s.verticalSpeedFpm)`.
- Modify: `qml/FlightHeader.qml:368-376` (a `Repeater` over `card.header.routeMarks` in place of the one TOD tick),
  `qml/Theme.qml` (`arcMarkReached: good`, `arcStepTickLength: 9`, `arcStepChevron: 5`)
- Test: `tests/qt_models_test.cpp` (`DashboardHeader`; update the test at about line 2633 that reads `todShare`)
- Docs: `docs/dashboard.md` (the ticks, D-273), `docs/replay.md` (the replay shows the same ticks)

**Interfaces:**
- Consumes: `RouteMarks`, `parseStepClimbs`, `PlanBrief::stepClimbs` (Task 10).
- Produces: `routeMarks` as a list of `{kind: "toc" | "step" | "tod", share: real, reached: bool}`. QML draws TOC and
  TOD as today's tick and a step as a shorter tick with a small upward chevron, all `Theme.arcTodTick` until reached,
  then `Theme.arcMarkReached`.

- [ ] **Step 1: Write the failing tests.** `DashboardHeader.MarksFromThePlan`: a planned flight whose fixes include
  TOC and TOD gives two unreached marks between 0 and 1. `DashboardHeader.MarksTurnGreenWhereFlown`: liftoff, samples,
  then `phase_changed` "cruise" at a known share give TOC reached at that share. `DashboardHeader.NoFixesNoMarks`
  replaces the `todShare == -1` check.
- [ ] **Step 2:** `ctest --preset x64-debug -R DashboardHeader`. Expected: FAIL.
- [ ] **Step 3:** implement the C++, then the QML.
- [ ] **Step 4:** `ctest --preset x64-debug -R DashboardHeader`, qmllint. Expected: PASS, clean.
- [ ] **Step 5:** check it: `BlockTime.exe --replay 2026-11-29T22:46:54.144Z --at approach --grab <scratch>.png`
  (flight 12, held after TOD). TOC sits near where cruise began (23:19Z) and TOD where descent began (00:03Z), both
  green. Then `--demo`: TOC and TOD are white before cruise.
- [ ] **Step 6:** commit: `Header: TOC, step and TOD ticks that move to where they happened and turn green (D-273)`.

### Task 12: Wind in the telemetry (F2)

The 1 Hz telemetry has no wind, so the log can't show how the wind changed on final (MMUN: the tower said 360 at 9,
the sim logged 0 kt at touchdown, the METAR was calm).

**Files:**
- Modify: `src/sim_vars.h` (`TelemetrySample` gains `double windDirDeg;  // AMBIENT WIND DIRECTION, degrees (true)`
  and `double windKt;  // AMBIENT WIND VELOCITY, knots`, placed before `title`, with the same two entries at the same
  place in `kTelemetryVars`, epsilon 1.0 each), `src/telemetry_json.h/.cpp` (fields `wind_dir_deg`, `wind_kt`,
  rounded to whole numbers; a line without them reads as 0)
- Test: `tests/telemetry_json_test.cpp`
- Docs: `docs/recorder.md` (the telemetry line's fields), `docs/notes/msfs-observed-behaviour.md` ("read in telemetry
  from 0.21.0", unverified; the touchdown definition already reads both)

- [ ] **Step 1: Write the failing tests.** `TelemetryJson.CarriesTheWind` (a round trip keeps 203 / 9); Review Focus
  5: `TelemetryJson.OldLineHasNoWind` (a 0.20 telemetry line reads with wind 0 and doesn't throw).
- [ ] **Step 2:** `ctest --preset x64-debug -R TelemetryJson`. Expected: FAIL.
- [ ] **Step 3:** implement.
- [ ] **Step 4:** `ctest --preset x64-debug -R "TelemetryJson|FlightReplay"`. Expected: PASS.
- [ ] **Step 5:** commit: `Telemetry: the sim's wind, so the log shows it on final (D-267)`.

### Task 13: The debrief: autoland, the wind on final, the prompt (R16, F2, F6)

On flight C the autopilot flew the approach and landed (it first went off 7 s after touchdown), and the airplane sat a
steady 10–12 m left of the centreline: the scenery's localiser, not Dave. The review was neutral about the autoland
and called the wind "a SayIntentions inconsistency".

**Files:**
- Modify: `src/debrief_review.h/.cpp` (`kSystemPrompt`, `buildReviewRequest`, two new functions)
- Test: `tests/debrief_review_test.cpp`
- Docs: `docs/debrief.md`, `docs/notes/claude-debrief.md`

**Interfaces:**
- `std::optional<int> autolandDisconnectS(const std::vector<LogLine>& events);`: when the last `cockpit` state at
  the touchdown has `autopilot` true, it returns the seconds from the touchdown to the first `cockpit` line with
  `autopilot` false. It returns nullopt for no autoland. With no disconnect logged before block in, it returns -1.
- `std::string windOnFinal(const std::vector<LogLine>& events);`: the telemetry nearest to 1,000 and 500 ft AGL after
  the last `approach` phase, plus the touchdown's wind. For example "Wind on final (the sim's, true): 1,000 ft 360° at
  9 kt; 500 ft 355° at 6 kt; touchdown calm." With no telemetry wind it returns "".
- `buildReviewRequest` adds, after the Landing line: "Autoland: the autopilot was engaged at touchdown and
  disconnected N s after." (when there was one) and the `windOnFinal` line (when it isn't empty).
- `kSystemPrompt` loses "No technique preferences beyond the checks (for example when to disconnect the autopilot)."
  and gains: "Dave flies alone an airliner built for two pilots. Flying the approach on the autopilot, and an autoland,
  is the safest, most stable, lowest-workload way to do it: name it and praise it when it happens, and never suggest
  hand-flying or an earlier disconnect. After an autoland, don't comment on the touchdown's centreline offset. The
  wind ATC speaks and the sim's wind can differ: never call that a fault or an inconsistency."

- [ ] **Step 1: Write the failing tests.**
  - `DebriefReview.AutolandFromTheCockpitLines`: autopilot on at touchdown and off 7 s after gives 7.
  - `DebriefReview.NoAutolandWhenOffBefore`.
  - `DebriefReview.WindOnFinalFromTelemetry`: synthetic lines at 1,010 and 495 ft AGL.
  - Review Focus 5: `DebriefReview.NoWindLineForOldLogs` (the `flight-klas-ksan` fixture gives "", and the request
    has no "Wind on final").
  - `DebriefReview.InstructionsCarryDavesCorrections` gains the autopilot sentence and the wind sentence, and loses the
    old example.
- [ ] **Step 2:** `ctest --preset x64-debug -R DebriefReview`. Expected: FAIL.
- [ ] **Step 3:** implement.
- [ ] **Step 4:** `ctest --preset x64-debug -R "DebriefReview|DebriefScore"`. Expected: PASS.
- [ ] **Step 5:** `blocktime-debrief.exe --log-dir "$env:LOCALAPPDATA\BlockTime\events" --flight
  2026-11-29T22:46:54.144Z --prompt`. The tool reads no database and writes nothing. The request should have the
  autoland line and no wind line (flight C has no telemetry wind). Then run it once with `--claude` (a few cents),
  read the review, and quote its landing paragraph in progress.md. The stored review isn't replaced.
- [ ] **Step 6:** commit: `Debrief: autoland praised, the wind on final, ATC's wind never a fault (D-268)`.

### Task 14: The autopilot panel in core (R12)

**Files:**
- Create: `src/autopilot_panel.h`, `src/autopilot_panel.cpp` (in `blocktime-core`), `tests/autopilot_panel_test.cpp`

**Interfaces:**
- `struct McpWindows { float iasMach = 0; bool iasBlank = false; int headingDeg = 0; int altitudeFt = 0; int vsFpm =
  0; bool vsBlank = false; };`
- `struct McpLights { bool lnav, hdgSel, hdgHold, vorLoc, loc, app, vnav, lvlChg, flch, vs, vsFpa, altHold, ap, at; };`
  (all false by default; each type's probe sets the ones it has)
- `struct McpPanel { std::optional<int> iasKt; std::optional<double> mach; int headingDeg = 0; int altitudeFt = 0;
  std::optional<int> vsFpm; std::string lateral, vertical; bool ap = false, at = false; bool operator==(const
  McpPanel&) const = default; };`
- `McpPanel mcpPanel(const McpWindows&, const McpLights&);`:
  - `iasMach < 10` is a mach (rounded to 0.01), otherwise knots. Both stay nullopt while blank, and so does V/S.
  - Lateral is the first lit of APP, LOC (`loc || vorLoc`), LNAV, HDG HOLD, HDG SEL, or "".
  - Vertical is the first lit of VNAV, LVL CHG, FLCH, V/S (`vs || vsFpa`), ALT HOLD, or "".
- `nlohmann::json toJson(const McpPanel&)`: `ias_kt`, `mach`, `hdg`, `alt_ft`, `vs_fpm` (each `null` when unset),
  `lateral`, `vertical`, `ap`, `at`.
- `inline constexpr std::chrono::seconds kPanelSettle{3};`
- `class AutopilotPanelMonitor { void onPanel(const McpPanel&, TimePoint now); std::optional<nlohmann::json>
  due(TimePoint now); void reset(); };`. `due` returns the panel's JSON once it differs from the last one written and
  has stayed unchanged for `kPanelSettle`. The first panel of a session is written once it settles.

- [ ] **Step 1: Write the failing tests.** `AutopilotPanel.MachBelowTen`, `AutopilotPanel.BlankWindowsAreNull`,
  `AutopilotPanel.LateralWords`, `AutopilotPanel.VerticalWords`, `AutopilotPanel.WrittenOnceSettled`. Review Focus 4:
  `AutopilotPanel.KnobSpinWritesOneLine`, where the heading goes 130→240 in steps every 100 ms over 10 s and `due`,
  polled every 100 ms, gives exactly one line, with `hdg` 240, 3 s after the last change.
  `AutopilotPanel.NothingNewNothingWritten`.
- [ ] **Step 2:** `ctest --preset x64-debug -R AutopilotPanel`. Expected: FAIL (doesn't compile).
- [ ] **Step 3:** implement.
- [ ] **Step 4:** `ctest --preset x64-debug -R AutopilotPanel`. Expected: PASS.
- [ ] **Step 5:** commit: `The autopilot panel: MCP windows and modes, written once settled (D-276)`.

### Task 15: The autopilot panel from PMDG, logged and in the debrief's timeline (R12)

**Files:**
- Modify: `src/cockpit_monitor.h` (`PmdgCockpit` gains `std::optional<McpPanel> mcp;`)
- Modify: `src/pmdg_probe_ng3.cpp` (`decodeCockpit737`): `MCP_IASMach`, `MCP_IASBlank`, `MCP_Heading`,
  `MCP_Altitude`, `MCP_VertSpeed`, `MCP_VertSpeedBlank`, and the lights `MCP_annunLNAV`, `MCP_annunHDG_SEL`,
  `MCP_annunVOR_LOC`, `MCP_annunAPP`, `MCP_annunVNAV`, `MCP_annunLVL_CHG`, `MCP_annunVS`, `MCP_annunALT_HOLD`; `ap` =
  `MCP_annunCMD_A || MCP_annunCMD_B`, `at` = `MCP_annunATArm`.
- Modify: `src/pmdg_probe_777.cpp` (`decodeCockpit777`): the same windows, and the lights `MCP_annunLNAV`,
  `MCP_annunHDG_HOLD`, `MCP_annunLOC`, `MCP_annunAPP`, `MCP_annunVNAV`, `MCP_annunFLCH`, `MCP_annunVS_FPA`,
  `MCP_annunALT_HOLD`; `ap` = `MCP_annunAP[0] || MCP_annunAP[1]`, `at` = `MCP_annunAT`. The 777 has no HDG SEL light.
- Modify: `src/recorder.cpp` (an `AutopilotPanelMonitor` beside `CockpitMonitor`, fed in `setCockpitCallback` when
  `p.mcp` is set, written by a `writePanel` built like `writeCockpit`, called where `writeCockpit()` is, about line
  389; reset with it)
- Modify: `src/debrief_review.cpp` (`buildTimeline`): an `autopilot_panel` line in the air reads "MCP: HDG 240 · ALT
  3,000 · HDG SEL / V/S", naming only the fields that changed since the last one.
- Modify: `src/flight_replay.cpp` if its list of non-flight event types needs `autopilot_panel` (it doesn't if it
  reads by flight id)
- Test: `tests/debrief_review_test.cpp`; `tests/pmdg_probe_test.cpp` if it covers the decoders with the SDK present
- Docs: `docs/recorder.md` (the event, D-276), `docs/notes/pmdg-variables-from-spad.md` (the fields read; "unverified
  until the next flight")

- [ ] **Step 1: Write the failing test.** `DebriefReview.TimelineShowsMcpChanges`: two `autopilot_panel` lines in the
  air give two timeline lines, the second naming only what changed.
- [ ] **Step 2:** `ctest --preset x64-debug -R DebriefReview`. Expected: FAIL.
- [ ] **Step 3:** implement, building with both SDK folders set (README's PMDG step) so both decoders compile at
  `/W4`.
- [ ] **Step 4:** `ctest --preset x64-debug` and `ctest --preset x64-release`. Expected: PASS.
- [ ] **Step 5:** commit: `Log the PMDG 737 and 777 MCP windows and modes as autopilot_panel (D-276)`.

### Task 16: The 777-300ER's three classes (R2)

**Files:**
- Modify: `data/aircraft/pmdg-777-300er.yaml`: `cabins: { first: 12, business: 42, economy: 316 }`, with the comment
  "Dave's layout (2026-11-29); the 370 total is SimBrief's max passengers". The holds stay as they are (Dave: totals
  matching is enough; PMDG loads the 82,020 lb as 82,018).
- Test: `tests/catalog_test.cpp` (if a test reads the shipped files), `tests/pricing_test.cpp` (no change expected:
  first fares already work)
- Docs: `docs/fleet.md` (the layout), `docs/notes/simbrief-airframes.md` (PMDG's holds 40,074 / 34,131 / 7,813 =
  82,018; cap the layout there only if PMDG ever refuses a full load)

- [ ] **Step 1: Write the failing test.** `AircraftFiles.Shipped777300erHasThreeClasses` in `tests/catalog_test.cpp`
  (12 / 42 / 316, 370 in all).
- [ ] **Step 2:** `ctest --preset x64-debug -R AircraftFiles`. Expected: FAIL.
- [ ] **Step 3:** edit the YAML.
- [ ] **Step 4:** `ctest --preset x64-debug -R "AircraftFiles|Loads|Pricing"`. Expected: PASS.
- [ ] **Step 5:** check it on a scratch copy (D-226): run the SQL below against the copy, then `--fly N771CR` with
  `--grab`. The board shows a 1ST FARES row and the money ring a first-fares slice.
- [ ] **Step 6:** commit: `777-300ER Standard: 12 first, 42 business, 316 economy (D-269)`.
- [ ] **Step 7:** put this SQL in the reply for Dave to run on his own airline with BlockTime closed. He backs up
  first (`Copy-Item "$env:LOCALAPPDATA\BlockTime\blocktime.db" "$env:LOCALAPPDATA\BlockTime\blocktime.before-777-cabins.db"`).
  Settled flights keep their own `flight_cabin` rows.

```sql
BEGIN;
DELETE FROM airplane_cabin WHERE airplane_id = (SELECT airplane_id FROM airplane WHERE registration = 'N771CR');
INSERT INTO airplane_cabin (airplane_id, cabin_class, seats)
  SELECT a.airplane_id, v.column1, v.column2
  FROM airplane a, (VALUES ('first', 12), ('business', 42), ('economy', 316)) v
  WHERE a.registration = 'N771CR';
COMMIT;
```

### Task 17: Flat steam gauges and the green fuel line, as Dave picked (R5, R9)

Needs Task 1's answer.

**Files:**
- Modify: `qml/SteamGauge.qml` (no glare rectangle; the bezel gradient becomes the picked ring; the face at the
  picked size; the hub stays), `qml/FuelGauge.qml` (the amber chevron becomes the solid green line, length 13, width
  2.2 on the 220 face), `qml/Theme.qml` (`gaugeRing`, `gaugeRingWidth`, `gaugePlanLine`; `gaugeBezelLight/Dark` go,
  and `gaugeGlare` goes once Task 18 removes `Lamp.qml`'s use of it)
- Docs: `docs/dashboard.md` (the gauges), D-271 completed in `docs/decisions.md` with the pick

- [ ] **Step 1:** implement as picked.
- [ ] **Step 2:** qmllint; `ctest --preset x64-debug -R "AltitudeFace|AirspeedDisplay"`. Expected: clean, PASS.
- [ ] **Step 3:** `--demo` with `--grab` of the in-flight panel: it matches the pick. The airspeed bug stays amber.
- [ ] **Step 4:** commit: `Flat steam gauges with a thin ring; the plan's fuel as a green line (D-271)`.

### Task 18: Lamps as LED bars, as Dave picked (R6)

Needs Task 1's answer.

**Files:**
- Modify: `qml/Lamp.qml` (the bar in place of the bezel, lens and dome; lit = the lens colour's bright stops plus a
  faint rectangular glow; off = `lampOff`; the D-195 flash unchanged; a lamp without a name draws the same bar at the
  debrief row's size), `qml/Theme.qml` (`lampBarWidth`, `lampBarHeight`, `lampBarRadius`, `lampOff`,
  `lampDebriefBarWidth`; `lampBezelLight/Dark` go), `qml/ChecksCard.qml` only if the row height needs it
- Docs: `docs/dashboard.md` (the lamps), D-272 completed with the pick (it supersedes D-179's lamp look)

- [ ] **Step 1:** implement as picked.
- [ ] **Step 2:** qmllint; `ctest --preset x64-debug -R Lamps`. Expected: clean, PASS.
- [ ] **Step 3:** `--grab` of the in-flight panel in `--demo` and of the debrief page: the bars match the pick, and
  the debrief's stage lamps line up with their rows.
- [ ] **Step 4:** commit: `Indicator lamps as LED bars, on the panel and the debrief (D-272)`.

### Task 19: The seat-belt announcement probe (R13)

The SAPI docs appear to list `L:SIAI_SEATBELT_LIGHT` (0 off, 1 on: the cabin crew's matching announcement) behind
`setVar`. That part of the page couldn't be read verbatim, and SI already announces on its own at times (flights A and
C), so BlockTime could double it. Nothing is built until Dave hears what one call does (D-174, D-277).

**Files:**
- Create: `tools/si-setvar.ps1`:
  - Parameters are `-Var` (default `SIAI_SEATBELT_LIGHT`), `-Value` (`0` or `1`) and `-Category` (default `L`).
  - It reads `sayintentions_api_key` and `sayintentions_developer_key` from `%LOCALAPPDATA%\BlockTime\settings.json`.
  - It sends `GET https://apipri.sayintentions.ai/sapi/setVar?api_key=<key>&var=<Var>&value=<Value>&category=<Category>`
    with the developer key in the `X-Developer-Key` header, as `docs/notes/sayintentions-api.md` describes.
  - It prints only the HTTP status and the body, never the keys.
- Docs: `docs/notes/sayintentions-api.md` (`setVar` as tried; the result once known), `README.md` (one line under
  the developer tools)

- [ ] **Step 1:** write the script. Check it with the sim closed: it should print SI's answer (likely an error, since
  no flight is loaded) and no key.
- [ ] **Step 2:** commit: `A probe script for SayIntentions' setVar (R13, D-277)`.
- [ ] **Step 3:** give Dave the probe steps in the reply (below, "Next flight"). The R13 build (an airborne ON/OFF
  switch move sends one `setVar`, logged as `si_seatbelt_sent`) goes to the next session, and only if the
  announcement came and wasn't doubled.

### Task 20: Release: docs, version, verification, review, push

**Files:**
- Modify: `CMakeLists.txt` (0.21.0), `docs/roadmap.md` (17b built), `docs/progress.md`, `docs/decisions.md` (D-271 and
  D-272 completed with the picks; any calls made while building as one ledger entry under the next free number, like D-265), `README.md` if a step
  changed

- [ ] **Step 1:** `cmake --build --preset x64-debug`, `cmake --build --preset x64-release`, `ctest --preset x64-debug`,
  `ctest --preset x64-release`, qmllint. Expected: no warnings, all tests pass, only ReplayBar's info line.
- [ ] **Step 2:** `blocktime-debrief` on flight 9 still prints score 88. `--grab` the dispatch report, the in-flight
  panel in `--demo`, and Flights' summary of flight 11.
- [ ] **Step 3:** `superpowers:requesting-code-review`, then `superpowers:receiving-code-review`. Fix with tests that
  fail first.
- [ ] **Step 4:** the progress entry (done, verified, unverified, "on your next flight"), commit, push `main` (D-121).

## On Dave's next flight (for the progress entry and the reply)

1. BlockTime shows v0.21.0. The 777 has 12 / 42 / 316 seats once he has run the SQL.
2. Dispatch report: LOAD and PLAN the same height. The board's numbers appear only as each row's flip ends, with ECO
   FARES / BUS FARES / 1ST FARES / ATC FEES / MAINT FEES, and GRD CREW right under CABIN CREW.
3. The runway sent to SimBrief is the one the spoken ATIS names, and the one most into the wind if it names several.
4. Header: TOC and TOD ticks at the plan's places, each jumping to where cruise or descent began and turning green.
   With a planned step climb, a step tick too. The pill bar sits 3 px lower. Gauges and lamps look as picked.
5. In descent: ALTITUDE follows "descend altitude N feet"; ALTIMETER says "SET AT FL…". ARR GATE shows SI's gate
   even when it matches no stand.
6. The log has `autopilot_panel` lines when a window or a mode changes, and telemetry lines carry `wind_dir_deg` /
   `wind_kt`. If a heading looks off by a factor or a mach reads as knots, tell Claude.
7. After a landing on a runway with a displaced threshold (KSAN 27 has 1,808 ft), "past the threshold" is measured
   from the real threshold.
8. The debrief praises an autoland and doesn't call ATC's wind an inconsistency.
9. **The R13 probe, in cruise:** with the seat-belt sign on, run
   `powershell -File tools\si-setvar.ps1 -Value 0` and listen for 30 s for the cabin crew's "seatbelt sign off". Then
   run it again with `-Value 1` for "on". Tell Claude what was heard, and whether SI also announced it on its own.
