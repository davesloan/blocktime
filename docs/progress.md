# Progress log

Newest entries at the top. Add an entry at the end of every working session.

## Template

```
## YYYY-MM-DD — <short title>

**Done:**
- ...

**Working / verified:**
- ...

**Unverified or broken:**
- ... (include what Dave should test in the sim and the expected result)

**Next step:**
- ...
```

---

## 2026-12-05 — Size Test spike: the sim lists parking at its main menu (branch `size-test`, D-342)

**Done:**
- On the branch `size-test` (`aea0ff1`, pushed, not merged): a Size Test screen in the sidebar. Type an ICAO, and
  BlockTime asks the sim for the airport's parking and lists the gates big enough for a 777-300ER and the cargo ramps
  big enough for a 777F, or "Cannot Land Here" for each. No tests or review: a throwaway.
- On `main`: milestone 26 (the gate check in New Journey and Edit legs) written up in `docs/roadmap.md` item 12;
  D-342; the main-menu finding in `docs/notes/msfs-observed-behaviour.md`.

**Working / verified:**
- Dave ran it at MSFS's main menu and it worked.

**Unverified or broken:**
- An ICAO the sim doesn't know may leave the spike waiting forever (no timeout).

**Next step:**
- Unchanged: milestone 23, the live view. Milestone 26 waits until Dave wants it.

---

## 2026-12-05 — Milestone 22 built: the Flight Board (0.32.0, D-340, D-341)

**Done:**
- All 6 plan tasks: the board's rows and estimates (`flight_board`, `board_estimates`); planes along the journey
  flight's track (`board_map`); `FlightBoardModel` with keyed boards so changed rows flip; the page with Now, Later
  today and Earlier today (`FlightBoardPage`, `BoardSection`, `BoardRow`) and the sidebar entry after Journeys; the map
  (`FleetMap`, the tile plugin shared as `DarkTiles`). `docs/rotations.md` "As built in 22".
- Fresh code review: no Critical. Fixed the three Important findings: the minute check parsed the whole flight log
  on the UI thread (now only its last 64 KB: 143 ms → 2 ms on a 4.4 MB log, and the rotation worker gains too); levels
  below FL180 were cut off in STATUS (now "CRUISE 17000"); the wheel over the map zoomed it instead of scrolling the
  page (now a plain map you drag).

**Working / verified:**
- Both presets build with no warnings; 1,651 tests pass in debug and release (run serially); qmllint clean except
  ReplayBar's old info line.
- Grabs on a scratch copy of the real airline (release and debug): Ship 10 on West Coast Hops - Reverse Rotation in
  the air along its track ("CCR 1308 · CRUISE FL320", later "DESCENT"), Now/Later/Earlier as in the mockup at 1920
  wide; with no rotation ships the entry is greyed; Flights' map still draws after the tile plugin moved.

**Unverified or broken:**
- Nothing touches the sim. On your next run of the release build you should see:
  1. **Flight Board** in the sidebar after Journeys (Money moved down one).
  2. Ship 10 on Now: its flight, FROM/TO, gate, DEP/ARR (dim), a STATUS that follows its day (BOARDING, PUSHBACK,
     TAXI OUT, CLIMB FL320, CRUISE, DESCENT, APPROACH, LANDED, TAXI IN, DEBOARDING, AT GATE) and EXPECTED in green.
  3. When a status changes (watch over a minute boundary), only that row's changed cells flip; nothing else moves.
  4. Later today lists its remaining legs with ON TIME and EXP DEP; Earlier today (click to open) the legs flown today.
  5. The map: Ship 10 filled and labelled in the air, outlined at the gate pointing at its next stop; hovering its
     row lights the plane (and the other way round); a click opens the rotation's page. The wheel over the map
     scrolls the page.
  6. While you record a flight the board doesn't change; after it, it catches up.
- Not checked by eye: a live flip (grabs are fixed at 6 s; the model's in-place update is tested), hover both ways.
- Deferred review minors: FROM and the plane show the previous airport for up to a minute between block in and the
  engine's settle; the board's reads aren't one transaction (a rare extra flip); started mid-recording, the board stays
  empty and greyed until the flight ends; the clock isn't aligned to the minute; a ship being removed lists its later
  legs as ON TIME until it parks; a few literal numbers in the new QML; a night-stopped ship with no parking record
  points north; `RotationWorkerTest` shares one `%TEMP%` folder so it fails under `ctest -j`.
- Seen in passing: `--demo` on the debug build's `BlockTime-dev` copy can't seed Demo Pacific (no BBJ2 SimBrief
  profile, no `rotations.yaml` there); use `--data-dir "%LOCALAPPDATA%\BlockTime" --demo` (`docs/notes/qt-setup.md`).

**Decisions (D-341):** ~~waiting on Dave~~ Accepted by Dave 2026-12-05: Claude's calls while building, mainly: a leg past its block in counts
as arrived even before the engine settles it; a plane is filled from block out to block in (taxiing too); an on-time
ARRIVED is dim; levels below FL180 in plain feet ("CRUISE 17000"); the map drags but doesn't wheel-zoom; the page
scrolls sideways in windows narrower than 1,564 px; the log check reads only the file's tail.

**Next step:**
- Milestone 23, the live view, in a new session from this entry.

---

## 2026-12-05 — Milestone 22 planned: the Flight Board (D-340)

**Done:**
- The plan: `docs/plans/2026-12-05-milestone-22-flight-board.md` (6 tasks, version 0.32.0), from `docs/rotations.md`
  and mockup `m21-flight-board.html` v4, in D-279's format:
  - the board's rows and estimates (plain C++, `flight_board`, `board_estimates`);
  - planes along the journey flight's track (`board_map`);
  - `FlightBoardModel` with keyed boards, so changed rows flip;
  - the page, its boards and the sidebar entry;
  - the map with hover both ways;
  - release, review and push.
- Claude's calls in D-340 (Proposed), listed in the plan's "Findings and Claude's calls".

**Working / verified:** docs only; nothing built.

**Unverified or broken:** nothing.

**Decisions for Dave (D-340):** the 16 calls in the plan, mainly: rotation ships only until 25; a click opens the
rotation's page until 23; planes along the stored track by airborne share; the ground statuses' timing; PAUSED and
NIGHT STOP statuses; GATE in 4 tiles.

**Dave's answers (2026-12-05):** the plan and D-340 approved as written.

**Next step:** a new session (D-121) builds milestone 22 from the plan.

---

## 2026-12-04 — Milestone 21 built: the rotation engine (0.31.0, D-338, D-339)

**Done:**
- All 9 plan tasks: migration 20 and the rotation store; `rotations.yaml` and the admin fees; the dispatcher; rolled
  timelines; the engine (one ordered stream of events, each its own transaction); the worker thread (paused while
  recording, runs at once after a page action); `--demo`'s Demo Pacific rotation; `blocktime-rotations`; Money's
  grouped lines; the Rotation section on a complete journey's page; Fleet's rotation cards. `docs/rotations.md` "As
  built in 21".
- Admin fees retuned at 85% loads (the plan's 95% left real legs about $1,900 short).
- Fresh code review: no critical findings. Fixed the one important one: a ship paused in the air could be flown by Dave
  and then jump to its leg's destination when the leg settled (`RotationEngineTest.PausedInTheAirCantBeFlownUntilItParks`).

**Working / verified:**
- Both presets build with no warnings; 1,622 tests pass in debug and release; qmllint clean except ReplayBar's old
  info line.
- `blocktime-rotations --days 3 --assign "West Coast Hops - Reverse Rotation" 10 --check-steps --lines` on a scratch
  copy of Dave's airline: 24 legs settled, 24 on time, net +$22,590 (about $940 a leg; night and 4:30 AM legs lose
  $1–6k, day legs earn $1–5k), 158 of 184 seats on average, "steps match".
- Grabs of Money (Demo Pacific's daily row), Fleet (teal card "Flying Demo Pacific", On Rotation) and Demo Pacific's
  page (ships, actions, days).

**Unverified or broken:**
- Nothing touches the sim. On your next run of the release build you should see:
  1. The app starts and migrates the airline to schema 20 (a notice names the backup, `blocktime.before-schema-20.db`).
  2. Copy `config\rotations.yaml` to `%LOCALAPPDATA%\BlockTime` first (README); without it the Rotation section says
     rotations don't fly.
  3. Open West Coast Hops - Reverse Rotation (complete): a teal Rotation section, "0 of 3 ships". Assign ship lists
     ships parked at one of its legs' origins; pick one: it reads "Ship N · Flying · at KSLC".
  4. Fleet: that ship's card turns teal, "Flying West Coast Hops - Reverse Rotation", On Rotation greyed.
  5. Over the next day: Money gets one row per day ("West Coast Hops - Reverse Rotation · 5 Dec · 6 legs"), opening to
     its legs; the page lists the day with on-time counts.
  6. While you record a flight nothing moves; after it, the legs that fell inside it appear, dated as they happened.
- Long legs aren't tuned: Demo Pacific's 1,250–3,000 nm legs lose $1k–$34k each (the admin fees were tuned on a 560 nm
  leg). Every leg is on time: the variation is mild until milestone 24's calibration.
- Deferred review minors: pause/remove clicked mid-recording applies from the recording's start; a journey whose leg
  facts can't be built stops its ships (even settling); one failing event stops every rotation; the engine rereads
  each ship's whole history every event (quadratic over long catch-ups); state is read just before each event's
  transaction; the plan's Phoenix/LA DST-night scenario has no test; the worker opens its connection without the shared
  pragma setup; a paused ship in the air reads "Paused · at <origin>".
- Seen in passing: `%LOCALAPPDATA%` holds over 100 leftover `BlockTime-scratch-*` folders from `--demo`/`--grab` runs,
  and scratch runs write their start line to the real `errors.log`.

**Decisions waiting on Dave:**
- ~~D-339~~ Accepted by Dave 2026-12-05: Claude's calls while building — admin fees at 85% loads, local ledger dates, Fleet's On Rotation
  button, the page's 14 days, the paused-in-the-air guard, and pause/remove timing.
- ~~Long-leg money~~: answered 2026-12-05, left to milestone 24's calibration (roadmap 24).

**Next step:**
- Milestone 22, the Flight Board, in a new session from this entry.

## 2026-12-04 — Milestone 21 planned: the rotation engine (D-338)

**Done:**
- The plan: `docs/plans/2026-12-04-milestone-21-rotation-engine.md` (9 tasks, migration 20, version 0.31.0), from
  `docs/rotations.md` in D-279's format:
  - Migration 20 and the rotation store (Assign ship, Pause, Resume, Remove, belly cargo, at most legs − 1).
  - `rotations.yaml`, the rotation's leg facts and the admin fees pinned to D-292's nets.
  - The dispatcher (the frozen day: slack, curfew, spacing, loads).
  - A leg's rolled timeline.
  - The engine (one ordered stream of events; the same rows live or caught up).
  - The worker thread and `blocktime-rotations`.
  - Money's grouped lines.
  - The rotation's page and Fleet's teal cards.
  - Release, review and push.
- Claude's calls in D-338 (Proposed), listed in the plan's "Findings and Claude's calls".

**Working / verified:** docs only; nothing built.

**Unverified or broken:** nothing.

**Decisions for Dave (D-338):**
1. A new `rotations.yaml` beside `rates.yaml`, rather than new keys in `rates.yaml`, so your copy keeps reading.
2. Version 0.31.0, skipping the spike's 0.30.0.
3. When two ships spend the night at one airport, their overnights don't count for spacing. Only the departures must
   be 30 minutes apart, and then each turn.
4. A curfew-dropped leg is deleted from the day, not kept as "dropped".
5. The admin fees' shape: (block hours + distance) × a ramp to 500 h, with rates per family.
6. The rotation's page: a Rotation section on the complete journey's page (Assign ship, belly cargo, ships with
   Pause/Resume/Remove, then the days).

**Dave's answers (2026-12-04):** the plan and D-338 approved as written.

**Next step:** a new session (D-121) builds milestone 21 from the plan.

---

## 2026-12-04 — Rotations and background flying designed: milestones 21–25 (D-328 to D-337)

**Done:**
- Dave completed his first journey (West Coast Hops - Reverse Rotation, KSLC–KPHX–KOAK–KPDX–KSLC, 737-800 Economy),
  then brainstormed rotations with Claude. The design is `docs/rotations.md`, approved by Dave:
  - a complete journey with ships assigned is a rotation, at most legs − 1 ships;
  - a dispatcher makes each ship's day every morning and freezes it; estimates move, re-plans only when the plan
    breaks (supersedes D-011's timetable-free loops);
  - one thread, one timer, ship objects; paused while Dave records; each leg's rolled timeline stored once and replayed
    through Dave's recording of the leg (approach A);
  - delays and rare events with real weather (NOAA's free TAF/METAR API), tuned to about 4 in 5 legs on time;
  - the Flight Board and a background flight's live view (mockups `docs/mockups/m21-flight-board.html` v4,
    `m21-live-view.html` v3);
  - taking over a leg as if Dave flew it.
- D-332 revises D-174: the event logs are what's guarded now, not the money (CLAUDE.md's working style updated).
  D-333: D-292's per-leg nets govern.
- design.md §7–8, the roadmap (item 11, milestones 21–25), money.md and the docs index brought in line; a note on the
  weather API (`docs/notes/aviation-weather-api.md`).

**Working / verified:** docs only; nothing built. The weather API answered by hand (TAFs for KSLC and EIDW, 72 h of
KSLC METARs).

**Unverified or broken:** nothing.

**Next step:**
- A new session for **milestone 21 — the engine**: write its plan from `docs/rotations.md` with writing-plans
  (`docs/plans/2026-12-0X-milestone-21-rotation-engine.md`, D-279's format), then build it. The plan picks the version
  (`main` is at 0.29.0; the dropped spike used 0.30.0 on its own branch).
- Later, own brainstorms: something to spend money on (D-290); early and late penalties.

---

## 2026-12-03 — Flown legs drawn as flown on a journey's whole map (D-327)

**Done:**
- A journey's whole-journey map draws each flown leg's stored track in the altitude colours (as Flights' map), not a
  solid line in the journey colour. Legs to fly stay gray dots; a hovered row's legs still light up white.
- `FlownLeg.track` (thinned to 400 points) in `journeyPageFacts`; `routeLegs` gives `runs`; `RouteMap` draws them.
- `blocktime-qt-tests` builds with `/bigobj`.

**Working / verified:**
- Debug and release build with no warnings; all tests pass (new: `JourneyPageModel.RouteLegsFlownTrackInAltitudeBands`).
- `--grab` of West Coast Hops - Reverse Rotation (release, scratch copy): KOAK–KPDX drawn as its track in orange,
  green and blue; the other three legs gray dots.

**Unverified or broken:**
- Nothing in the sim needed. On the next flown journey leg, the whole map should show that leg's track in colour.

**Next step:**
- Unchanged from the entry below.

---

## 2026-12-03 — A PMDG cockpit freeze after landing; the leg credited by hand (D-326)

**Done:**
- Diagnosed Dave's lost KOAK–KPDX leg (CCR1308, West Coast Hops - Reverse Rotation leg 3). From the event log: touchdown
  on 10R at 21:52:27Z, then from about 21:53:15Z the PMDG cockpit froze (flaps stopped at 77.8% for 3½ min; Dave
  couldn't click anything), but the airplane still taxied. The brake read as set at Gate D14 at 21:55:57Z. The engines
  were never shut down, so no block in; the main menu then discarded it (D-072).
- BlockTime isn't the cause as far as the evidence goes: it only reads from the sim (no events, SetData or LVar
  writes), and nothing it did lines up with 21:53 (the last SayIntentions seat-belt call was at 21:16).
- Credited the leg (Dave's call, D-326): inserted the missing `block_in` and `phase_changed` arrived into the log;
  the original is in `%LOCALAPPDATA%\BlockTime\originals\`, the database backup in `blocktime.before-credit-1308.db`.

**Working / verified:**
- On a scratch copy of Dave's data, the release build settled it at startup: "leg 3 of 4 flown", parked at Gate D14,
  the route on the map, the usual money lines (fares $24,840; fuel $6,710).

**Unverified or broken:**
- Dave's real airline settles at the app's next start; not yet seen. The debrief (Claude) runs then too.

**Next step:**
- Dave opens BlockTime and checks the settled leg; then on with milestone 19 testing.

---

## 2026-12-03 — The dashboard redesign spike is dropped (D-325)

**Done:**
- Milestone 20 was built on `dashboard-redesign-v1` (0.30.0: plan, build, its own progress entry and D-324 are all on
  that branch, pushed to `origin`). Dave tried it in replays and dropped all of it (D-325).
- Switched back to `main` (0.29.0) and rebuilt x64-release from it. The branch is kept, locally and on `origin`.

**Working / verified:** release builds with no warnings; 1,562 tests pass.

**Unverified or broken:** nothing new on `main`.

**Next step:**
- Dave test-flies the journey work (milestones 19–19d) on `main`, then audits those flights with the flight-audit
  skill.
- An idea Dave raised, not started: warn while building a journey when a stop has no gate big enough for the chosen
  type (e.g. a 777 at KABQ or KMEM). The recorder already reads each airport's `TAXI_PARKING` (type and radius); it's
  unknown whether facility requests are answered at the main menu (check Dave's event logs first, then a probe).

---

## 2026-12-03 — Milestone 20 designed: the dashboard redesign, a spike (D-322, D-323)

**Done:**
- Brainstormed a lighter Live with Dave. The design is `docs/dashboard-redesign.md`, and it is approved:
  - a live map beside a shorter header (no route line, no collapse), with the pill full width under both;
  - odometer counters (IAS, MACH, GS | ALT, FUEL, TIME) in place of the steam gauges, with the lamps in two bordered
    stacks beside them (ALT STD no longer shown);
  - the ATC card gone, and only the readouts Dave kept, phase by phase.
- Approved look: `docs/mockups/m20-header-map.html`; the counters' wheels on their own: `docs/mockups/m20-counters.html`.
- D-322: the build is a spike on the branch `dashboard-redesign-v1`, merged by fast-forward only if Dave keeps it.
  D-323: display only; nothing collected, logged or scored changes.

**Working / verified:** docs only; nothing built.

**Unverified or broken:** nothing.

**Next step:**
- A new session: `git switch -c dashboard-redesign-v1` from `main` (or `git switch dashboard-redesign-v1` if the
  branch already exists), then write the milestone plan from `docs/dashboard-redesign.md` with writing-plans
  (`docs/plans/2026-12-03-milestone-20-dashboard-redesign.md`, D-279's format), commit it on the branch, and build
  from it there. Version 0.30.0 on the branch. Don't commit the build to `main` (D-322).

---

## 2026-12-02 — Free flights take SimBrief's passenger cut (D-321)

**Done:**
- Import from SimBrief accepts fewer passengers than the flight on every flight, not only journey legs: the import
  trims the cabins (economy first), the fares fall and the report says "SimBrief offloaded N passengers…". More
  passengers are still refused, and so is a cut after Accept. `ExpectedLoad::journeyLeg` is gone.

**Working / verified:**
- x64-release builds with no warnings; all tests pass, with `Dispatch.FreeFlightTakesSimbriefsPassengers`,
  `Dispatch.FreeFlightMorePassengersRefused` and `Simbrief.AcceptsFewerPassengers` new or changed.

**Unverified or broken:**
- Not tried against a real OFP from a weight-limited airport. Next such free flight: Import should succeed with
  "SimBrief offloaded N passengers…" and the economy fares lower than before the import.

**Next step:**
- Nothing queued for this change.

## 2026-12-02 — Hovering a leg lights it up on the journey's map (D-320)

**Done:**
- With Whole journey selected, hovering a leg row (or a chain's heading) draws that leg, or its whole connecting
  chain, in white on the map: thicker line for flown legs, bigger dots for legs to fly. Rows carry `group`, routeLegs
  entries `leg`. `--leg 0` opens `--journey` on Whole journey.
- Test `JourneyPageModel.RowsNameTheLegsTheyLightUp`; checked with `--demo --journey "Demo North Atlantic" --leg 0
  --grab` and a row forced as hovered (a chain of flown legs, and a leg to fly).

**Working / verified:** debug and release build with no warnings, 1,561 tests pass. qmllint reports one Info that was
already there (an unused import in `ReplayBar.qml`, untouched).

**Unverified:** a real mouse hover (the grabs forced the hovered row). Nothing needs the sim.

**Next step:**
- Dave: on Globetrotter Northeast's Whole journey, hover a few legs and the KBOS → EGCC chain.

---

## 2026-12-02 — A connecting tick says where its chain boarded (D-319)

**Done:**
- Dave reported Globetrotter Northeast's chains starting a leg too early. Not a bug: the tick means "keeps the previous
  leg's load" (D-307), so ticks on KBOS→CYYR and CYYR→BIKF make KPIT→KBOS the chain's first leg. To make that visible,
  a ticked box in New Journey and Edit legs now shows "FROM <ICAO>" in amber under it: the chain's first origin.
- Test `NewJourneyRig.ConnectingLegNamesWhereItsChainBoarded`; checked with `--demo --new-journey --grab`.

**Working / verified:** debug and release build with no warnings, qmllint clean, 1,560 tests pass.

**Unverified:** nothing in the sim. Dave still has to re-tick his journey (see next step).

**Next step:**
- Dave: in Globetrotter Northeast's Edit legs, untick legs 6, 7, 25 and 26 and tick 7, 8, 26 and 27 (each should say
  FROM KBOS and FROM RJTT).

---

## 2026-12-02 — Milestone 19d built: journey fixes and conveniences (0.29.0)

**Done** (plan `docs/plans/2026-12-02-milestone-19d-journey-fixes.md`, D-316, D-317, D-318):
- **Core:** a journey can start on a clicked leg. `canStartAtLeg`, `nextLegPlan(..., chosenLeg)`, planning accepts
  it, and with nothing flown a planned leg is the next leg. `greatCirclePoints` for the maps.
- **New Journey:** no add row once the loop is closed; Reverse Legs (chains kept); Clone This Journey on each card;
  Save Airport on the add row.
- **The sidebar's Journeys** always shows the list.
- **A journey's page:**
  - The whole journey and a leg to fly on the dark tiles: flown legs as lines, legs to fly as gray dots.
  - Each leg to fly lists the ships parked at its origin. A clickable one starts or resumes the journey and opens
    Your Flight's form for that leg.
- **Red buttons:** every Cancel and Delete is red. `ConfirmDialog` and `DangerButton` replace the in-place Delete
  question and WorkingCard's own dialog.
- **Review** (fresh reviewer): no Critical. Two Important findings fixed with tests:
  - A click while another flight was planned started the journey, then silently didn't open the form. It now refuses
    first.
  - After closing the form without dispatching, the clicked leg couldn't be clicked again.

**Working / verified:**
- Debug and release build with no warnings; 1559 tests pass in both; qmllint reports only ReplayBar's old info line.
- Grabs (debug, and release at 0.29.0):
  - The list with Clone This Journey.
  - New Journey with Save Airport (disabled while empty).
  - North Atlantic's next leg: dotted map, "Parked at BIKF:" with Ship 4 clickable.
  - Demo West's whole loop in dots; Demo Pacific's flown loop as lines, fitted.
  - Red Delete.

**Unverified (needs clicks; `--grab` can't click). On your next run you should see** (no sim needed):
1. On a journey's page or New Journey, click Journeys in the sidebar → the list. New Journey again → an empty form.
2. Clone This Journey on a card → New Journey with its legs, a blank name, no add row and Reverse Legs (the card's
   page doesn't open).
3. Reverse Legs → the legs run the other way; a connecting chain is entered from its other end.
4. Change the last leg's airport → the add row and Close the loop come back.
5. Type a code in the add row, click Save Airport → exactly one leg added, the cursor in the next row.
6. A planned journey with an idle ship at a chain start: click "Ship N" in the list or the panel → the journey starts
   and Your Flight's form opens for that leg (on Mountain Loop-style loops, the clicked leg, not the first one from
   that airport).
7. Cancel that form, back on Journeys → the ship is still clickable on the same leg; click it → the form for that leg.
8. With a free flight planned, click a ship → "Flight … is already planned: cancel it before flying a leg." and
   nothing changes.
9. Delete on a journey → a popup: Keep it (or Esc) changes nothing; Delete returns to the list without it. Cancel
   flight on Your Flight uses the same popup.
10. Every Cancel and Delete is red.
11. Not tested by eye: a loop crossing the antimeridian (no demo journey crosses 180°). The map should fit across the
    Pacific without a line around the world.

**Deferred minors from the review:**
- A stale page whose ship moved drops the chosen leg silently (the form's journey line shows which leg).
- flyLeg's own refusal texts are asserted only as non-empty.
- The map refits (undoing a pan or zoom) and rebuilds its dots on every page change.
- The panel keeps two MapViews alive with a tile URL.
- ConfirmDialog: `onAboutToShow` would be safer than `onOpened`; its scrim colour isn't in Theme (as CloseFlightDialog).
- ReverseKeepsChains doesn't assert `canSave`.
- `cloneFrom` picks layout 0 silently if the journey's layout is gone.

**Decisions for Dave:** D-318 (Proposed), Claude's calls while building:
- A paused journey's connecting next leg lists idle ships.
- The two review fixes above.
- The leg index and "Parked at" text come from C++.
- Ship links don't select the row, and rows with ships are taller.
- The map fit across the antimeridian.
- Esc in a popup keeps it.
- A release-only test warning fixed.

**Dave's answers (2026-12-02):** D-318 approved.

**Next step:** Dave runs 0.29.0 and the checks above; then the first real journey flight (19a–19c's
sim checks), then rotations.

## 2026-12-02 — Milestone 19d planned: journey fixes and conveniences

**Done:**
- Brainstormed Dave's requests after using 19c. D-316 records Dave's decisions. **Free flights are never journey
  legs, and legs stay in loop order.**
- Spec: `docs/journeys.md` "Milestone 19d"; the roadmap entry.
- The plan: `docs/plans/2026-12-02-milestone-19d-journey-fixes.md` (7 tasks, no migration, version 0.29.0):
  - Journeys in the sidebar always shows the list.
  - Clone This Journey on each card.
  - Save Airport; a closed loop without the add row; Reverse Legs.
  - Maps on the dark tiles, including a dotted map for a leg to fly.
  - The ships parked at each unflown leg's origin, clickable to start, resume or continue on that leg.
  - Red Cancel and Delete buttons, and a Delete popup.
- Claude's calls in D-317 (Proposed):
  - A clicked ship can start on a chosen leg, with nothing flown, without a migration (a planned leg is the next
    leg).
  - Which ships are listed and which are clickable.
  - Maps draw legs to fly as dots at great-circle points (Qt Location has no dashed lines).
  - Reverse Legs only when nothing is flown or planned.
  - Save Airport on the add row only.
  - A shared ConfirmDialog with "Keep it" and a red button.
  - Return airplane keeps its in-place question.

**Dave's answers (2026-12-02):** D-317 approved.

**Next step:** a new session (D-121) builds 19d from the plan.

## 2026-12-02 — Milestone 19c built: a journey's page (0.28.0)

**Done** (plan `docs/plans/2026-12-02-milestone-19c-journey-page.md`, D-314, D-315):
- A journey's page facts in one read (`journey_page.h`): flown legs' flights with gates at both ends, plan facts and
  measurements; legs to fly at full load (or the chain's load as flown) with the money preview; the layout's ships.
  Continue Journey's load code moved to `journeyLegLoads`, shared with the page.
- `JourneyPageModel` and the page (`JourneyPage.qml`, `JourneyLegList.qml`, `JourneyLegPanel.qml`): a card opens it;
  header, tiles, buttons by state; Start/Resume pick a ship in place (or say why none can); Delete asks first; the
  leg list with chains and the fold; the panel for the whole loop, a flown leg (track, times, ground with ESTIMATED,
  money, Open in Flights) or a leg to fly (load, estimate, ground, money before fuel). Edit legs returns to the page.
- Live's header: "Around the World · leg 14 of 32" under the cities for a journey leg, also in a replay.
- `--journey <name>` and `--leg <n>`; the demo's flown legs have phases, services and money.
- Tests: failed asserts in debug test runs no longer open the Abort / Retry / Ignore dialog (`tests/no_crash_dialogs.cpp`).
- Review (fresh reviewer): no Critical; one Important fixed (opening a journey kept the last one's open Delete
  question, ship choice or message), and the to-fly headings and "Start with:" now come from C++.

**Working / verified:** debug and release build with no warnings; 1535 tests pass in both; qmllint reports only
ReplayBar's old info line. Release `--demo --grab` checked by eye: the list, North Atlantic's next leg (money at full
load) and flown leg 2 (track, ESTIMATED catering, money), Rockies paused (Resume), Pacific complete (Delete only),
and Live's journey line.

**On your next flight you should see** (the first real journey flight, so 19a's items are here too):
1. Journeys → click a journey's card: its page opens on the next leg (or Whole journey when planned).
2. Planned journey → Start: a button per ship parked at a leg's start ("Ship 4 at KBOS"); pick one → the page shows
   Continue Journey, and the Fleet card has the journey border and Continue Journey.
3. Continue Journey (page or Fleet) opens Your Flight's form with the leg fixed and the journey line above it.
4. If SimBrief cuts passengers, the form says "SimBrief offloaded N passengers…".
5. From planning to block in, Live's header shows "<journey> · leg N of M" under the cities.
6. After block in: Live's notice "<journey>: leg N of M flown."; the page shows the leg flown with its map, gates at
   both ends, times, ground services and money, and opens on the next leg.
7. Pause, Resume (pick the ship) and Delete (asks first) do what they say; Pause and Delete are hidden while a leg is
   planned, and the main button reads "Your flight".

**Unverified or deferred (from the review, minor):**
- Continue Journey does nothing visible when dispatch refuses it (as Fleet's; the refusal shows only on Live's form).
- Journey previews use the rates read at startup (a restart picks up an edited `rates.yaml`).
- Not checked by eye: the leg list scrolling to the next leg when a long, unfolded journey is opened from its card.
- A few sizes in QML aren't Theme tokens (`fontSizeTitle + 4`, `fontSizeLabel - 1`, the choice text's 60% width).
- No tests yet for `reload()` keeping the selected leg, `selectLeg` unfolding, or a 3-leg chain whose middle leg
  isn't flown (the preview carries the start's load).
- A flown leg's money Profit row sits just below the panel's fold at 1080 p (it scrolls); a 170 px map lost the track.
- `%LOCALAPPDATA%` holds ~80 old `BlockTime-scratch-*` folders from earlier runs.

**Dave's answers (2026-12-02):** D-315 approved; milestone 19c (and with it milestone 19) closed.

**Decisions confirmed:** D-315, Claude's calls while building: reuse the planned flight's journey fields for
Live's line; a connecting leg's preview looks up its chain for the flown load; buttons on a row under the tiles; the
fold row unfolds on click; a flown leg's date is local block in; the page re-reads on settle, save and when Journeys
is shown; the demo prefers a ship with a SimBrief profile; page-model tests in their own file; the no-dialog test file.

**Next step:** milestone 19 is built. Next on the roadmap: rotations and background flying (D-075), then the Flight
Board (D-144); each starts with a brainstorm and a plan in a new session (D-121).

## 2026-12-02 — Milestone 19c planned: a journey's page

**Done:**
- The plan: `docs/plans/2026-12-02-milestone-19c-journey-page.md` (7 tasks, no migration, version 0.28.0). A core
  read of a journey's page facts (`journey_page.h`), a `JourneyPageModel` with every text and the actions (Start,
  Continue Journey, Pause, Resume, Edit legs, Delete), the page per mockup v4 screen 2, a richer demo, and
  `--journey <name>` / `--leg <n>` for checking it with `--grab`.
- Claude's calls in D-314 (Proposed): buttons by state (Edit legs hidden on a complete journey), Start/Resume pick
  the ship on the page and only attach it, the fold rule, preview pricing for a journey with no ship, money grouping.

**Dave's answers (2026-12-02):** D-314 approved, with two changes now in the plan: a flown leg shows the gates at
both ends (the departure spot is stored in `flight.origin_parking`, D-148), and Live's header gets a journey line
("Around the World · leg 14 of 32", Task 6). The plan has 7 tasks.

**Next step:** a new session (D-121) builds 19c from the plan.

## 2026-12-02 — Milestone 19b built: the Journeys list and New Journey (0.27.0)

**Done** (plan `docs/plans/2026-12-02-milestone-19b-journeys-list-and-new-journey.md`, D-311–D-313):
- One check for drafts (`journey_draft.h`): the rules, unknown airports, range warnings, refusals and the flight
  numbers as typed. `createJourney` and the new `updateJourney` (Edit legs) both go through it.
- Journeys page: a card per journey, flying first, with its leg bar, loop mini map, state pill and where it is.
- New Journey form (`NewJourneyModel`, `NewJourneyPage.qml`): name, layout, start, starting number, skipped digits,
  legs typed one after another, connecting boxes, Close the loop, live checks; Create makes a real journey.
- `--demo` seeds a journey in every state (flying, paused, planned, complete); `--new-journey` opens the form (with
  the mockup's legs under `--demo`).
- Review fixes (D-313): new legs can't split the flown ones into two runs; unflown legs are numbered above every
  flown one; focus moves to the next row after a code.

**Working / verified:** debug and release build with no warnings; 1505 tests pass in both; qmllint reports only
ReplayBar's old info line. Release `--demo --grab` of the list and of `--new-journey` checked by eye.

**On your next run you should see** (no sim test needed):
1. Journeys lists your journeys as cards; a new airline shows the empty text.
2. New Journey: type a name, a start, and legs (Enter or Tab after each code moves to the next row); the checks turn
   green at 4 legs, 2,000 nm and the loop closed; Create returns to the list with a Planned card.
3. Its flight numbers start from the hundred above your highest journey number and are odd east, even west.

**Unverified or broken:**
- Deferred minors: clicking ✕, a skip digit or Connecting while a To field holds an unapplied code drops it (or needs a
  second click); the ship refusal shows only after Save; a round-the-world mini map draws as an open strip.
- Edit legs has no button until 19c's journey page (D-311); it's tested through the model only.

**Dave's answers:** D-313 confirmed (2026-12-02) — locked legs (flown + planned) must stay one run; unflown legs are renumbered
above every locked number; editing a complete journey is allowed (19c decides if the button shows).

**Next step:** a new session (D-121) plans 19c, the journey page.

## 2026-12-02 — Milestone 19b planned: the Journeys list, New Journey and Edit legs

**Done:**
- The plan: `docs/plans/2026-12-02-milestone-19b-journeys-list-and-new-journey.md` (7 tasks, no migration, version
  0.27.0). One core check for drafts (`journey_draft.h`) behind the form, `createJourney` and a new `updateJourney`;
  the list model and cards (leg bar, loop mini map, pills); `--demo` with a journey in every state; the New Journey
  form's model and page; `--new-journey` for grabbing the form.
- Dave: Start, Resume, Pause, Delete and Edit legs' buttons wait for 19c's journey page (D-311). Until 19c a journey
  can be created and listed but not flown.
- Claude's calls in the plan: D-312 (Proposed): editing renumbers unflown legs in flying order; what's fixed once a
  leg is flown; names unique ignoring case; mini maps without tiles.

**Dave's answers:** the plan and D-312 approved (2026-12-02).

**Next step:** a new session (D-121) builds 19b from the plan.

## 2026-12-02 — Milestone 19a built: the journeys foundation (0.26.0)

**Done** (plan `docs/plans/2026-12-01-milestone-19a-journeys-foundation.md`, D-307–D-310):
- Aircraft files: `max_range_nm` and the GSX fallback `ground_min` per type.
- Journey rules and generated flight numbers (odd east, even west, skipped digits, 100–9999, unique).
- Migration 19: journey tables and two link tables; `flight` and `planned_flight` unchanged.
- The journey store: create, list, start (mid-loop too), pause, resume, delete, derived state and next leg; the
  number guards in leasing, planning and Change flight; a ship on a journey can't be returned.
- Continue Journey on the Fleet card: the dispatch form with the leg fixed, full load or the carried load.
- SimBrief's passenger cuts accepted on journey legs before Accept (economy first); refused after.
- Settling: a leg linked in settleFlight's transaction; the ship released after the last leg; a diversion pauses.
  Live's notice says which leg was flown, that the journey is complete, or why it paused.
- Measurements per flown leg with GSX gaps filled (`AirlineSession::journeyMeasurements`, for 19c).
- Journeys in the sidebar after Fleet (a count until 19b); `--demo` seeds a flying and a planned journey.

**Working / verified:** debug and release build with no warnings; 1472 tests pass in both; qmllint reports only
ReplayBar's old info line. `--demo --grab` of Journeys and Fleet checked by eye (the count; Ship 1's journey card
with Continue Journey and "Demo North Atlantic · next BIKF → EIDW"). A fresh reviewer found no Critical or Important
issues.

**Unverified (no journey can be created in the app until 19b, so nothing to fly yet):** on the first journey flight
after 19b, the Fleet card should show the journey border and Continue Journey; the form the journey line and fixed
fields; a SimBrief passenger cut the "SimBrief offloaded N passengers…" line; and after block in, Live's notice
"<journey>: leg N of M flown."

**Deferred minors (from the review):**
- createPlannedFlight/updatePlannedFlight don't check a linked leg's origin, destination and number against the
  flight's, and changeFlight would fall back to a free draft if the next leg disagreed (unreachable today).
- A refused Continue Journey leaves Dave on Fleet without its message (as Fly does).
- `--fly` on a ship on a journey opens a free-flight form, refused only at Dispatch.
- pauseJourney/deleteJourney need `AirlineSession::airlineIcao()` from 19b's callers.

**For 19b's plan:** a leg into a runway too short for the layout leaves the journey stuck (refuse at creation, or
keep Pause reachable); journey names are unique case-sensitively; a diversion on a connecting leg deserves a test
once journeys can be created.

**Closed (2026-12-02):** Dave approved D-310, Claude's calls while building: a diversion on the first leg makes the journey
Planned again; refuelling gaps as minutes per lb; a leg with no fuel added needs no refuelling; Journeys is
`--page 3` and Money moves to 4; `--demo` seeds journeys with made-up flights.

**Next step:** a new session (D-121) plans and builds 19b (the Journeys list, New Journey, Edit legs).

## 2026-12-01 — Milestone 19 designed (Journeys); 19a planned

**Done:**
- Milestone 19's brainstorm with Dave: `docs/journeys.md` (D-307, Dave; D-308, Claude's calls, approved except the GSX
  fallback minutes). A journey and a rotation are one object: a loop in one layout (4+ legs, 2,000+ nm), planned in
  full, flown at full load so every leg is measured worst case, complete when every leg is flown, later assignable as
  a rotation. Connecting legs (fuel stops) carry the load; SimBrief's passenger and cargo cuts accepted; generated
  flight numbers (odd east, even west, FAA 91.159; skipped last digits; unique across the airline); start at any
  leg; pause, resume with any ship of the layout, delete. Supersedes D-075 and the Journeys part of D-144 and D-298.
- Mockups with Dave (v1–v4); v4 approved: `docs/mockups/m19-journeys.html`.
- A fresh reviewer read the design; its three questions went to Dave (passenger cuts, delete, flight numbers).
- Split into 19a (foundation), 19b (list and New Journey), 19c (a journey's page), one after another (Dave).
- The plan: `docs/plans/2026-12-01-milestone-19a-journeys-foundation.md` (9 tasks, migration 19, version 0.26.0),
  with its own calls in D-309 (Proposed).
- `.superpowers/` (the mockup companion's files) added to `.gitignore`.

**For comparison** (Dave's GSX times so far, from the database): 737s catering 1–3.5 min, refuelling 2–4, boarding
5–9, deboarding 2–7; 777-300ER at 352–370 passengers catering 4, refuelling 6–7, boarding 18–19, deboarding 5–9. No
flight has two runs of one service.

**Dave's answers:** the GSX fallback minutes (D-308) and the plan's calls (D-309) approved (2026-12-01).

**Next step:** a new session (D-121) builds 19a from the plan.

## 2026-12-01 — Milestone 18c built: ships (0.25.0)

**Done:**
- The plan `docs/plans/2026-12-01-milestone-18c-ships.md`, all 7 tasks, on `main`. Migration 18: `layout`,
  `layout_cabin`, `layout_hold` and `simbrief_profile` replace the airplane's registration, tail, cabins, holds, limits
  and SimBrief rows; it backs up to `blocktime.before-schema-18.db` first and seeds each layout's profile from its
  newest leased ship. Airplanes are "Ship N (layout)" everywhere (Fleet, the aircraft screen, Live, New Flight, the
  logbook, the feed, the replay). Add Aircraft starts from the layout and asks for a screenshot only when the layout
  has no profile; New screenshot updates the layout's profile for every ship of it. `--fly <ship number>`.
- 737-800 Premium (was Two-class) and Economy (was All-economy); the 737-600 removed.
- Docs: `docs/ships.md` ("As built"), `database.md`, `fleet.md`, `design.md`, `dispatch.md`, `recorder.md`, README
  (upgrade steps), roadmap. D-306 (Proposed) logs the build's own calls.
- `Ships.DISABLED_DavesAirlineCopy` ran migration 18 on a scratch copy of Dave's airline: Ships 4, 6 and 7 leased,
  three profiles seeded, the logbook's longest "Ship 2 (777-300ER Standard)". Dave's own file was never opened.

**Working / verified:**
- The final review's one Important finding fixed: Fly on a ship whose layout has no profile did nothing visible; the
  Fleet card now reads "Needs SimBrief profile", disabled. Deferred minors: the migration seeds a layout's profile from
  its newest ship, not the planned one (only with two ships of a layout); `writeProfile`'s INSERT OR REPLACE;
  New screenshot enabled while another ship of the layout has a flight planned; no planned flight in the migration
  fixture; the start-up sync rewrites seats and holds each launch (D-099).
- Debug and release build with no warnings; all 1,411 tests pass; qmllint reports only ReplayBar's info line. Demo grabs of
  Fleet, the aircraft screen and Add Aircraft (pick, empty) checked by eye.

**Unverified or broken:**
- Not run in the sim. On the next flight Dave should see: Fleet's cards Ship 4, 6 and 7; Add Aircraft offering the
  737-800 Economy with "profile read" and no screenshot; New Flight's SimBrief link opening the layout's profile, and
  SayIntentions leaving the sim's registration alone (if each profile's registration is its livery's default); the
  feed's "STARTED RECORDING  Ship N  KXXX → KYYY".
- Whether each of the three seeded SimBrief profiles carries its livery's default registration: Dave checks in
  SimBrief.

**Dave's answers:** D-306 approved (2026-12-01). Milestone 18c closed.

**Next step:** milestone 19's brainstorm (Journeys) from D-303, in a new session.

## 2026-12-01 — Milestone 18c planned: ships (and Journeys rethought)

**Done:**
- Milestone 19's brainstorm started, and Dave rethought Journeys (D-303): planned in full first, then flown a leg at a
  time, with the remaining legs editable; mainly a template for rotations and a way to group flights. Whether they
  must be loops is open for its brainstorm.
- Dave found a problem with airplane identity while making liveries: BlockTime needed one SimBrief profile per
  airplane, and a plan registration that differs from the sim's makes SayIntentions rewrite it, which loses PMDG's
  saved configuration (filed by registration). Designed with him: `docs/ships.md` (D-304, Dave; D-305, Claude's calls,
  approved). One SimBrief profile and livery per layout; airplanes are "Ship N (layout)", N the `airplane_id`; no
  registrations or tail numbers; the layout owns seats, holds, weights and limits (supersedes D-082's copy at lease
  except the lease rate); 737-800 Premium and Economy; the 737-600 removed. A fresh reviewer read the design first;
  its four questions went into it (one answered by Dave: the layout owns it all).
- The plan: `docs/plans/2026-12-01-milestone-18c-ships.md` (7 tasks, migration 18, version 0.25.0). Roadmap: 18c
  inserted before Journeys.

**Dave's answers:** the design and D-305's calls approved (2026-12-01).

**Next step:** a new session (D-121) builds 18c from the plan, then milestone 19's brainstorm continues from D-303.

## 2026-12-01 — 737-800 Two-class: 12 first, 148 economy, holds 7,846 / 9,799 lb (D-302)

**Done:**
- `data/aircraft/pmdg-737-800.yaml`'s Two-class layout is Dave's: 12 first, 148 economy; hold shares 7,846 forward /
  9,799 aft (his 17,645 lb max cargo as PMDG splits it). Test `AircraftFiles.Shipped737800TwoClassIsDavesLayout`;
  five tests that read the shipped catalog updated to the new numbers.
- Build fix: copying `data/aircraft` next to the exe is its own always-run target (`blocktime-aircraft-data`). As a
  `POST_BUILD` step it ran only when the exe relinked, so a YAML-only change never reached the app.

**Working / verified:**
- Debug and release build with no warnings; all 1,386 tests pass.

- N800CR (leased before, was 16 business / 144 economy and 7,784 / 9,861 lb holds) re-seated on Dave's airline with
  the SQL below, BlockTime closed, backup `blocktime.before-738-cabins.db`; integrity and foreign-key checks clean. It
  had no planned flight; settled flights keep their own `flight_cabin` rows.

**Unverified or broken:**
- Not yet seen in the app: N800CR's New Flight should offer 12 first / 148 economy and holds of 7,846 / 9,799 lb.

```sql
BEGIN;
DELETE FROM airplane_cabin WHERE airplane_id = (SELECT airplane_id FROM airplane WHERE registration = 'N800CR');
INSERT INTO airplane_cabin (airplane_id, cabin_class, seats)
  SELECT a.airplane_id, v.column1, v.column2
  FROM airplane a, (VALUES ('first', 12), ('economy', 148)) v
  WHERE a.registration = 'N800CR';
UPDATE airplane_hold SET max_lb = 7846
  WHERE hold = 'forward' AND airplane_id = (SELECT airplane_id FROM airplane WHERE registration = 'N800CR');
UPDATE airplane_hold SET max_lb = 9799
  WHERE hold = 'aft' AND airplane_id = (SELECT airplane_id FROM airplane WHERE registration = 'N800CR');
COMMIT;
```

**Next step:**
- Unchanged from the entry below.

## 2026-12-01 — Fix step 4 built: tracks in the database, LiveFlight, the recorder split (0.24.0)

**Done** (plan `docs/plans/2026-12-01-fix-step-4-journeys-groundwork.md`, D-300, D-301):
- **Tracks in the database** (review 2.3): migration 17 (`flight_track`, `flight_track_point`, `docs/database.md`).
  Settling stores the track behind its own savepoint; a startup backfill (in `app_main.cpp`, before Flights loads)
  fills flights settled earlier from their logs. Tracks are thinned by shape (`flight_track.cpp`: Douglas–Peucker at
  10 m; the ends, the highest point and both sides of each altitude-band change kept; 2,000 points at most). Flights
  reads tracks from the database; `flight_history.*` and the worker thread that re-read every log at startup are gone.
- **One LiveFlight** (review 3.3, 3.1's duplication): `live_flight.h` holds the flight on show, its times, phase, route
  progress, plan timeline, pre-flight log and predictions. `RecorderBridge` feeds it before every signal and follows
  one flight source; the header, Pre-Flight and in-flight models read it, and no model reads another
  (`docs/dashboard.md`, last section).
- **The recorder split** (review 3.5): `EventSink` (the durability rules), `FlightSession` (the detectors, tracker and
  monitors) and `RecorderObserver` in `blocktime-core`; `Recorder::run` is the log, the connection and the loop
  (`docs/recorder.md`, "Inside the recorder").
- Code review (fresh reviewer): no Critical. Fixed from it: D-301 amended with the build-time choices; a test for a
  track that can't be written while settling (the money still settles, the reason goes to errors.log); the real-data
  test refuses Dave's own folder.

**Working / verified:**
- Both presets build with no warnings; 1,385 tests pass on each; qmllint only ReplayBar's old info line.
- On a copy of Dave's data (0.23.0): the backfill gave all 13 flights a track in 1.5 s, 98–377 points each
  (KSFO–KLAS: 249, against 1,411 under the old thinning); drawn over the full log it matches at 1.5 km scale.
- Release grab of Flights: v0.24.0, the stored track in its colours, "FL350 · 703 nm". Debug `--demo` grab of Live
  reads as before (progress, distance, arrival, On time).
- Two of Dave's logged flights (KSAN–KSJC, KBFI–KPDX) re-recorded through `FlightSession` give the same block out,
  block in and every phase in order as logged.

**Unverified or broken:**
- Not run in the sim (no new SimVar or SDK field, D-174). On Dave's next flight he should see:
  1. At startup of 0.24.0: Flights' maps as before (the backfill runs once, about 1.5 s, before the window).
  2. In flight: the header's route progress, arrival estimate and On time/Early/Delayed, and the in-flight panel's TOC,
     TOD and landing estimates ticking as before.
  3. After Settle Up: the new flight on Flights with its map and "FL… · N nm" on the summary at once.
  4. `errors.log`: no "without its track" or "Backfilling tracks" lines.

**Deferred minors** (from the review): the backfill counts a flight whose track had under two points and re-reads its
log each start; a flight whose log isn't found makes each start scan older flight files; nothing warns if a Live model
is built on a different flight source; Flights re-reads a track on each map call (no cache); `TrackPoint` lives in a
header that pulls in the database headers.

**Dave's answers:** every ruling made while building, recorded in D-301, is approved (2026-12-01).

**Next step:** a new session plans milestone 19, Journeys (design.md §16, D-298), starting with its brainstorm.

## 2026-12-01 — Fix step 4 decided: all three, with shape-aware thinning (D-300)

**Done:**
- The logbook's split bar now rounds its ends like the Next slot bar (a5180e0).
- Dave chose to build fix step 4 in full before milestone 19 (D-300): the `flight_track_point` table with a backfill
  from the logs (review 2.3), `LiveFlight` (3.3) and the `Recorder::run` split with a re-record test (3.5). Tracks
  are thinned by shape (Douglas–Peucker, about 10 m) with 2,000 points as a cap, replacing D-060's every-Nth thinning.
- Measured for the decision: a 1:26 flight's log is about 4.5 MB with about 5,000 position samples; today's thinning
  kept 1,411 points and the map looked the same as the full log. A 10-hour flight would keep a taxi point only every
  ~150 m.

**Next step:** a new session (D-121) writes fix step 4's plan in writing-plans' format (D-279) from review sections
2.3, 3.3 and 3.5 (`docs/reviews/2026-11-27-technical-review.md`) and D-300, then builds it. Milestone 19 follows.

## 2026-11-30 — Milestone 18b built: the pilot logbook (0.23.0)

**Done** (plan `docs/plans/2026-11-30-milestone-18b-logbook.md`, D-293, D-299):
- Mockup `docs/mockups/m18b-logbook.html` (table, family lines, stat tiles). **Dave picked C, the stat tiles**
  (recorded in D-299).
- Core: `src/logbook.h` (`readLogbook`, `emptyLogbook`, `logbookHours`, `logbookBlockTime`, `logbookAverage`). It
  counts every `flight` row with the same block expression as `hoursFlown()`; the longest is by block time, shown where
  it parked, a tie going to the earlier flight.
- `AirlineSession::logbook()`, `FleetState::logbook`, `FleetModel::logbookRows` (with `share` and `splitText` for the
  tiles' bar, added after Dave's pick), `longestRoute`, `longestAirplane`.
- Fleet's character sheet: LOGBOOK tiles (Flights, Hours, Avg block), a bar split by family hours with each family's
  hours under it, and the longest flight. It replaces "Hours flown". Version 0.23.0. Specs: fleet.md, design.md,
  roadmap.md.

**Working / verified:**
- Tests: `Logbook.*` (8), `FleetModel.LogbookRows`, `FleetModel.LogbookEmpty`,
  `AirlineSessionTest.LogbookFromTheDatabase`. All 1,344 pass on x64-debug and x64-release, no warnings, and qmllint
  reports only ReplayBar's old info line.
- `--grab --page 2` on a scratch copy of Dave's airline: 13 / 18.4 / 1:25, 737 · 11.7 h, 777 · 6.7 h, Longest
  KSAN–KSLC 1:59, 777-300ER · N916SX (a returned airplane: its flights stay).
- Code review (fresh reviewer): no Critical or Important findings. Deferred minors: `logbookRows` is rebuilt on each
  QML read; tile values could overflow past about 1,000 hours. The split bar's square ends (`clip` ignores the
  radius) were fixed afterwards at Dave's request: each segment rounds its own outer corners.

**Unverified:** nothing needs the sim (D-174). On 0.23.0 Dave should see:
1. BlockTime shows v0.23.0. Fleet's character sheet has the LOGBOOK tiles and no "Hours flown" line.
2. Flights 13, Hours 18.4, Avg block 1:25; the bar reads 737 · 11.7 h and 777 · 6.7 h; Longest KSAN–KSLC 1:59 with
   777-300ER · N916SX under it.
3. After his next settled flight: Flights goes up by one, Hours still matches the Next slot bar, the bar shifts toward
   that family, and Longest changes if the flight ran longer than 1:59.

**Next step:** decide fix step 4 (tracks table, `LiveFlight`, the `Recorder::run` split) before planning milestone 19,
Journeys (D-298), in a new session (D-121).

## 2026-11-30 — Milestone 18b planned: the pilot logbook

**Done:**
- Dave first asked for milestone 19's plan, then switched to 18b, which comes first. His answers on Journeys are
  recorded for milestone 19's brainstorm (D-298): their own screen, legs added as he goes, and a journey is a loop that
  ends back at its first origin. design.md §16 and the roadmap note it; D-144's planning form is superseded.
- 18b's brief brainstorm (D-299): D-293's Flights, Hours and Avg Block Time by family and in total, plus the longest
  flight. Every flight Dave flew himself counts, flown deliveries included.
- The plan: `docs/plans/2026-11-30-milestone-18b-logbook.md` (5 tasks, version 0.23.0). Task 1 is a mockup with three
  layouts (a table, family lines, stat tiles) that stops for Dave's pick. No schema change.
- Dave's airline today (read-only query): 737 9 flights / 11.7 h / avg 1:18; 777 4 / 6.7 / 1:41; Total 13 / 18.4 /
  1:25; longest KSAN–KSLC 1:59 on N916SX.

**Dave's answers:** the plan and Claude's calls in D-299 are approved (2026-11-30): the longest by block time, shown
with where it parked; hours in tenths, averages in h:mm; the Total replaces "Hours flown"; no per-airplane logbook.

**Still open from the roadmap:** fix step 4 (tracks table, `LiveFlight`, the `Recorder::run` split) is listed before
milestone 19. Since 16b, Flights reads every flight file, so the tracks table may not be needed; decide before
planning 19.

**Next step:** a new session builds 18b from the plan (D-121), starting with the mockup.

## 2026-11-30 — Milestone 18 closed (0.22.3)

**Done:** Dave flew a test flight on the latest build (0.22.3: milestone 18's money, the seat-belt announcement and the
SimBrief offload fixes) and reported everything worked, the seat-belt cabin announcements included. He asked for no
audit. Approved: D-296 (the seat-belt announcement) and the two older calls still marked Proposed, D-278 and D-281
(milestone 17b). Every milestone 18 decision (D-283 to D-297) is now Accepted. The roadmap marks milestone 18 done.

**Working / verified:** Dave's test flight in the sim (his report; no log audit, at his request).

**Unverified:** nothing known.

**Next step:** milestone 18b, the pilot logbook (D-293), in a new session (D-121), starting with its brainstorm and
mockups.

## 2026-11-30 — SimBrief's left-behind bags count too (0.22.3)

**Done** (D-297's bags addendum, Dave's call):
- Dave re-imported CCR212 (MMSD–MMMX, N781CR, 184 passengers) on 0.22.2 and nothing changed. His stored plan has
  `freight_added` 0 and `weights.cargo` 8,419: SimBrief, MLW-limited, dropped the 45 lb of freight and 1,701 of the
  10,120 lb of bags. 0.22.2 compared freight only (45 vs 0, inside 100 lb).
- `SimbriefPlan::cargoTotalLb` (weights.cargo), `cargoOffload` → `Offload{cargoLb, bagsLb}` against bags plus cargo,
  `offloadNote` for the report's line, `bagsOnBoardLb` (dispatch_report.h) for the Load line.
- A bags-only cut after Accept imports with the money unchanged; a freight cut after Accept is still refused.

**Working / verified:**
- Tests: `Simbrief.CargoOffload` (with CCR212's numbers), `Simbrief.OffloadNote`, `BagsOnBoard.SimbriefsWhenItLeftSomeBehind`,
  `Dispatch.ImportTakesSimbriefsLeftBehindBags`, `Dispatch.BagsLeftBehindAfterAcceptImport`; all 1,333 pass, no warnings.

**Unverified:**
- Dave's CCR212: Re-import from SimBrief. Expect "SimBrief offloaded 45 lb of cargo and left 1,701 lb of bags behind
  for its weight limits; this flight now carries no cargo.", the Load line "184 of 184 seats · 8,419 lb bags (1,701 lb
  left behind) · holds …", and no Cargo income line ($15 less profit).

**Next step:**
- Dave flies CCR212 on 0.22.3.

## 2026-11-30 — SimBrief's offloaded cargo is imported (0.22.2)

**Done** (D-297, Dave's call):
- Dave's planned flight couldn't be imported: SimBrief cut its cargo for its weight limits, and the import check
  refused it ("Open SimBrief to generate it again"), which would only cut it again.
- `cargoOffloadLb` (simbrief.h): the cargo SimBrief left behind beyond the check's tolerance. `loadMismatch` now
  refuses only more cargo than the flight (plus different passengers or flight number, as before).
- The import, before Accept, sets the planned flight's cargo to SimBrief's freight (`setPlannedCargo`, in the plan's
  transaction), so the preview, Accept and settlement price what is carried. The dispatch report shows "SimBrief
  offloaded N lb of cargo for its weight limits; this flight now carries M lb." After Accept a cut is refused.

**Working / verified:**
- Tests: `Simbrief.LoadCheck`, `Simbrief.CargoOffload`, `Dispatch.ImportTakesSimbriefsLowerCargo`,
  `Dispatch.OffloadAfterAcceptIsRefused`; all 1,329 pass, no warnings.

**Unverified:**
- Dave's own flight: press **Import from SimBrief** again on the same planned flight (no cancel needed). Expect the
  offload line under the board, a smaller cargo figure and a lower Cargo income line.

**Next step:**
- Dave flies the planned flight on 0.22.2 (it also carries 0.22.1's seat-belt checks).

## 2026-11-30 — The seat-belt announcement, built untried (0.22.1)

**Done** (D-296, supersedes D-277's "probe first"; Dave asked for it in the build he flies next, with 0.22.0's money):
- `SeatbeltAnnouncer` (core, `seatbelt_announcer.h`): a prime at block out with the sign as it is (OFF 0, AUTO or ON
  1), then each move of the PMDG selector to ON (1) or OFF (0) between liftoff and touchdown once it has rested 3 s.
  AUTO, moves on the ground and repeats send nothing and are logged as `skipped`.
- FlightWatcher sends SAPI `setVar?var=SIAI_SEATBELT_LIGHT&value=…&category=L` through `Planner::setVar` (QtPlanner:
  developer key in the header, 8 s timeout, keys masked in the body and Qt's error text).
- Logging: `si_seatbelt` lines (`step` = `skipped`, `request` with the URL as `api_key=<redacted>` and the params,
  `response` with `http_status`, `body`, `elapsed_ms`, `result`, `error`), each with the trigger state (selector,
  airborne, gear, phase, last value sent, seconds settled). The response shows on Live: "SEAT BELT SIGN  OFF sent to
  SayIntentions  (ok)".
- Probe: the recorder reads the sim's `L:SIAI_SEATBELT_LIGHT` once a second on change and logs `si_seatbelt_lvar`
  (also a Live line, "SI SEAT BELT L:VAR  1").
- The seat-belt announcements in Dave's earlier logs were ones he triggered by hand in the SayIntentions app (Dave,
  2026-11-30): SI doesn't make them by itself, which is what this automates. (A first draft of this entry misread them
  as SI's own.)
- Specs: design.md §13.6b, recorder.md, roadmap, the SAPI notes. Version 0.22.1. No schema change; the money code and
  migration 16 untouched.

**Working / verified:** debug and release build with no warnings; 1,326 tests pass in both (27 new: the announcer, the
URL and redaction, the log lines, the feed text, four FlightWatcher tests with a fake planner). `--demo` can't send a
call: its block out happens before FlightWatcher exists and it has no cockpit lines.

**Unverified:** everything in the sim. Whether `setVar` answers 200, whether SI's cabin crew speak, whether `L:SIAI_SEATBELT_LIGHT` exists in the sim at all.

**On Dave's next flight (0.22.1):**
0. Don't trigger the seat-belt announcement in the SayIntentions app this flight, so anything heard is BlockTime's.
1. At pushback, Live shows "SEAT BELT SIGN  ON sent to SayIntentions  (ok)" (the prime). No announcement expected on
   the ground.
2. Seat belts OFF in the climb: within about 5 s Live shows "SEAT BELT SIGN  OFF sent to SayIntentions  (ok)", and the
   cabin crew announce it once (not twice) within about 30 s.
3. Seat belts ON before the descent: the same with ON, and one announcement.
4. Report: what was heard after each move and how many times; and the `si_seatbelt` and `si_seatbelt_lvar` lines
   (the flight's log file, or Claude reads them).

**Next step:** read Dave's flight log after the test flight; then confirm or change D-296.

## 2026-11-30 — Milestone 18 built: the money (0.22.0)

**Done** (plan `docs/plans/2026-11-30-milestone-18-money.md`, spec `docs/money.md`, D-283 to D-295):
- **Rates** (D-285): economy $90 + $0.10/nm; VIP $300 + $0.45/nm a seat; charter $12,500 a block hour (2 h minimum);
  777 ground crew $7,500 a turn and maintenance $2,500 a block hour; freighter cargo per family (737 BCF $42 +
  $0.042/nm, 777F $29 + $0.029/nm per 100 lb; belly cargo unchanged); `self_delivery_bonus: 1000`. `rates.yaml` and
  `Rates{}` agree (a test).
- **The lease per block hour** (D-284): each aircraft file's `lease_per_block_hour` (737-600 $500, BBJ2 $600, 737-800
  $940, BCF $340, 777-200ER $3,270, 777-300ER $4,000, 777F $5,195), copied onto the airplane at lease; a **Lease**
  line on every flight ("1.9 h × $940"), the last cost, re-worked from the real block time at settlement. LEASE on the
  board, purple with the crew on the ring; a longer flight's summary says "+$95 vs the dispatch report: 6 minutes
  longer than planned".
- **Leasing** charges nothing, Return refunds nothing, instant delivery is free, a new airline starts at $0 and a lease
  is refused only below $0 ("Cash is below zero (−$5). Fly a leg to bring it back first."). Gone: monthly charges,
  refunds, opening cash, the delivery fee, `starting_cash`, the aircraft screen's lease month bar, Fleet's
  Leases / month. The minute tick charges nothing.
- **Deliveries** (D-287): a flown delivery's only line is the $1,000 Self-Delivery Bonus (BONUS on the board).
- **Loads** (D-286): 777 airliners roll 60–90% at night.
- **Migration 16** (D-288, D-294): rebuilds `airplane` with `hourly_lease_cents` (frozen literals, checked against the
  aircraft files by a test), drops `lease_charge`, `lease_refund` and `instant_delivery_line`, empties the ledger, drops
  a planned flight's old-rate acceptance, then a new C++ migration step (`resetFlightMoney`) prices every settled
  flight again with frozen rates. Flights accepted on the dispatch report get their breakdown replaced, so their
  summaries keep their workings.
- **Balance tests** (`money_balance_test.cpp`): the reference legs land in their bands with the shipped files, and
  short legs pay best per hour (D-216).
- Specs updated (design.md §5, §6, §9, §11, §12; database.md; fleet.md; dispatch.md; roadmap), README's upgrade steps,
  version 0.22.0.

**The reset on a copy of Dave's airline** (the disabled test `MoneyReset.DISABLED_DavesAirlineCopy`):

| # | Flight | Net |
|---|---|---|
| 1 | Delivery KBFI–KPDX, N814SX | $1,000 |
| 2 | VIP KPDX–KSFO, N814SX | $14,175 |
| 3 | KSAN–KSLC, N916SX | $15,960 |
| 4 | KSLC–KLAS, N916SX | $23,345 |
| 5 | VIP KSFO–KLAS, N814SX | $13,130 |
| 6 | Charter KLAS–KSAN, N814SX | $19,040 |
| 7 | VIP KSAN–KSJC, N814SX | $12,585 |
| 8 | VIP KSJC–KSAN, N814SX | $13,580 |
| 9 | Delivery KBFI–KPDX, N818SX | $1,000 |
| 10 | KSAN–MMSD, N781CR | $10,840 |
| 11 | KMEM–KTPA, N771CR | $36,345 |
| 12 | KTPA–MMUN, N771CR | $37,605 |
| | **Balance** | **$198,605** |

Every flight matches the brainstorm's table; flight 11 is $5 under it (the second model's figure). Flights 9–12
rebuild their workings; 1–8 say "no working kept".

**Code review** (a fresh reviewer, no Critical): fixed the one Important finding. Settlement priced the hourly lines
from the recorder's `block_time_s` (which truncates in − out) while the summary rebuilds from the stored whole-second
times, so about half of all flights were a second apart; with the 777's lease and maintenance at about $2 a second,
roughly one 777 summary in five would have lost its workings. Settlement now uses the stored times
(`Settlement.SettlesOnTheStoredBlockTime`). Also: the frozen-rates tests say to delete them, never edit migration 16,
if a later rate change trips them; stale comments fixed. Deferred minors: `resetRates()` starts from `Rates{}`'s
defaults (every field is set today); migration 16's step uses live helpers (the schema-14 tests would catch a break);
dead code (`costLine`, `leasePeriodStart`, `formatLeasePeriod`); no test that an unknown type code fails migration 16
cleanly.

**Dave's answers:** D-295 confirmed (2026-11-30). Upgrade step 1 done on his airline: no planned flight; the new
`rates.yaml` copied in (old one kept as `rates.before-0.22.yaml`); `starting_cash` removed from `airline.yaml` (old
one kept as `airline.before-0.22.yaml`). D-295, Claude's calls while building: migration 16 also drops a planned flight's
old-rate acceptance; the bonus's category arrived a commit early; the unused `Rates` parameters stay; `founded_on`
stays in `airline.yaml`.

**Working / verified:** debug and release build with no warnings; 1,299 tests pass in both. qmllint: only ReplayBar's old info line. Grabs on a scratch copy of Dave's airline with the new
rates.yaml: Money shows $198,605 with lines like "N771CR KTPA–MMUN · Lease −$7,145"; Fleet has no Leases / month and
shows the schema-16 backup notice.

**Unverified:** the board's LEASE row and a delivery's BONUS row in the real app (Dispatch needs SayIntentions; both are
unit-tested); the first real flight on 0.22.0.

**On Dave's first start and flight on 0.22.0:**
1. (Done 2026-11-30.) The new `rates.yaml` is in place and `starting_cash` is gone from `airline.yaml`.
2. Opening BlockTime makes `blocktime.before-schema-16.db`; Money shows $198,605, starting with flight 1's $1,000 bonus.
3. Flights 9–12's summaries show each line's working; flights 1–8 say "no working kept".
4. New Flight on a 737-800, then Dispatch: the board shows LEASE and the preview a Lease line.
5. A flight that runs longer than planned: its summary's Lease line says "+$X vs the dispatch report: N minutes longer
   than planned".
6. A 777 departing at night rolls loads of 60–90%.

**Next step:** milestone 18b (the pilot logbook) in a new session, starting with its brainstorm (D-293).

## 2026-11-30 — Milestone 18 brainstormed and planned: the money

**Done:**
- A brainstorm with Dave set the money (spec `docs/money.md`, decisions D-283 to D-294). It covers:
  - the targets (a 1:45 737-800 leg about $10–17k, the 777 about 2×, a year of 12 legs a month about $1.5–2.5M);
  - the lease per block hour as a flight line, with no monthly charge and no refund;
  - the new rates, with 777 costs raised and freighter rates per family;
  - 777 night loads of 60–90%;
  - free deliveries with a $1,000 bonus;
  - no floor, no reputation or programs, no deposit, no flights-per-month setting;
  - rotations' ADMIN FEES rules for later.
- Dave chose a one-time reset: migration 16 empties the ledger and prices every settled flight again with frozen
  rates. Flights 9–12's accepted breakdowns are re-priced too, so their summaries keep their workings.
- The plan: `docs/plans/2026-11-30-milestone-18-money.md` (9 tasks, version 0.22.0). Milestone 18b, the pilot
  logbook, is added to the roadmap (D-293).
- Superseded: D-217 by D-283; D-096 and D-132 by D-284 (and D-083's monthly charges); D-220 by D-291; D-245's
  refund and instant delivery price by D-284 and D-287.

**The reset on Dave's airline (the brainstorm's model; a second model got $5 less):**

| # | Flight | Net |
|---|---|---|
| 1 | Delivery KBFI–KPDX, BBJ2 N814SX | $1,000 |
| 2 | VIP KPDX–KSFO, BBJ2 | $14,175 |
| 3 | KSAN–KSLC, 777-300ER N916SX | $15,960 |
| 4 | KSLC–KLAS, 777-300ER N916SX | $23,345 |
| 5 | VIP KSFO–KLAS, BBJ2 | $13,130 |
| 6 | Charter KLAS–KSAN, BBJ2 | $19,040 |
| 7 | VIP KSAN–KSJC, BBJ2 | $12,585 |
| 8 | VIP KSJC–KSAN, BBJ2 | $13,580 |
| 9 | Delivery KBFI–KPDX, 737-800 N818SX | $1,000 |
| 10 | KSAN–MMSD, 737-800 N781CR | $10,840 |
| 11 | KMEM–KTPA, 777-300ER N771CR | $36,350 |
| 12 | KTPA–MMUN, 777-300ER N771CR | $37,605 |
| | **Balance** | **about $198,600** |

**Found while planning:** Dave's airline is still at schema 14: 0.21.0's migration 15 hasn't run there yet.
0.22.0 runs 15 and 16 together behind one backup (`blocktime.before-schema-16.db`). There's no planned flight, and
Dave won't plan one before 0.22.0.

**Dave's answers:** the plan and D-294's calls are approved, along with D-292's ramp of the admin fees to about
500 h (2026-11-30).

**Next step:** a new session builds milestone 18 from the plan (D-121), then milestone 18b starts with its brainstorm.

## 2026-11-30 — Dave's answers after 17b: Ground crew, N771CR's cabins

**Done:**
- N771CR's cabins set to 12 first / 42 business / 316 economy on Dave's airline (backup
  `blocktime.before-777-cabins.db`; integrity and foreign-key checks clean).
- "Handling" is "Ground crew" everywhere (D-282): migration 15 relabels the ledger category; the preview's label
  matches. Schema version 15.
- Dave's answers recorded: "scroll automatically" is a scrollbar when needed (as built); at MMUN he parked at
  SayIntentions' gate, whose numbers come from SI's TaxiTuner maps (`docs/notes/sayintentions-api.md`).

**Working / verified:** 1,269 tests pass in debug and release, no warnings. `Migration15RenamesHandling` checks
only the label changes.

**Unverified:** the first start of the release build on Dave's airline runs migration 15 (it copies the airline
aside first, `blocktime.before-schema-15.db`); the Money page should then say "Ground crew".

**Next step:** Dave flies on 0.21.0; then milestone 18 in a new session.

: fixes from the first flights on 0.20.0 (0.21.0)

**Done** (plan `docs/plans/2026-11-29-milestone-17b-fixes.md`, twenty tasks; D-266 to D-281):
- **Log bugs:** displaced thresholds from `LENGTH` (MSFS 2020 reads `ENABLE` 0 everywhere, D-266); a GSX service
  that goes requested → completed with no performing counts from the request (flight A's catering); ARR GATE falls
  back to SayIntentions' gate when it matches no stand ("Terminal 2 Gate 18" reads "18"); RouteMap fits the track only
  once the map is ready and sized (the summary stuck on San Diego).
- **Dispatch report:** LOAD and PLAN the same height; the board's short labels (ECO FARES, BUS FARES, 1ST FARES,
  ATC FEES, MAINT FEES, GRD CREW right under CABIN CREW, a fourth purple on the ring); rows wait blank and each tile
  shows its character only when its flap ends. The working panel keeps the ledger's names.
- **The runway sent to SimBrief** (D-270): the runways the spoken ATIS names for that use, else SI's lists, and the
  one most into the METAR's wind (KMEM now gives 27, not 36L).
- **Header:** TOC, step climb and TOD ticks at the plan's places, moving to where cruise, a step or descent began and
  turning green (D-273, `route_marks.h`); the phase pill 3 px lower.
- **In-flight panel:** ALTIMETER asides "SET AT FL195" and "STD AT 18,000" from the plan; the ATC card reads
  "descend altitude 3,000 feet", "climb FL350" and "Descend via NOSA1B, to 3,000"; flat steam gauges with a 2 px ring
  and the plan's fuel as a green line (D-271); lamps as 34 × 7 LED bars, off in #434C59, on the panel and the debrief
  (D-272). Your Flight's summary fills a tall window (D-275).
- **The log:** telemetry carries `wind_dir_deg` / `wind_kt` (D-267); a new `autopilot_panel` event with the PMDG MCP's
  windows and modes, written once settled for 3 s (D-276).
- **Debrief** (D-268): the request says when the autopilot was on at touchdown and how long after it came off, and the
  sim's wind near 1,000 and 500 ft (logs from 0.21.0); the instructions praise the autopilot and an autoland and never
  call ATC's wind against the sim's a fault. Each MCP change in the air is a timeline line.
- **777-300ER Standard:** 12 first, 42 business, 316 economy (D-269). `tools\si-setvar.ps1`, the seat-belt probe
  (D-277).

**Working / verified:** debug and release build with no warnings; 1,268 tests pass in both (after the review fixes); qmllint shows only
ReplayBar's old info line. `blocktime-debrief` on flight 9 still prints score 88; on flight C (`--prompt`) the request
has "Autoland: the autopilot was engaged at touchdown and disconnected 7 s after." and no wind line (an old log); one
`--claude` run on flight C praised it: "This was an autoland … exactly the low-workload, stable way to bring a two-crew
jet in single-handed", with no centreline or wind remark (the stored review isn't replaced). Grabs on a scratch copy
of the airline: the dispatch report on N781CR and N771CR (cards equal, the new labels), Flights' summary of flight 12
(map framed KTPA–MMUN), flight 12's replay held in the climb (TOC and TOD white at the plan's places) and at approach
(both green where cruise and descent began; it first showed a false step at TOC, now fixed), the flat gauges and the
lamp strip in cruise, the debrief's lamps beside their rows, and the release build's panel. The board's flip was
checked with an offscreen QML harness grabbing at 0, 120, 600 and 1,300 ms: no row shows numbers before its turn. The
777 cabin SQL ran cleanly on the scratch copy (`foreign_key_check` empty, integrity ok, the form rolls first-class
loads).

**Review (one fresh reviewer, one fix pass):** no Critical or Important findings; nothing can lose log lines or touch
money or stored history, and the telemetry layout change is guarded by the existing `static_assert`. Five Minor
findings, all fixed with tests that failed first: step climbs now read the indicated altitude (true altitude drifted
893 ft at FL330 on flight 11, enough to mark a step on a long-haul); without a route no flown tick is drawn at the
origin; a summary settled before the session shows its ticks green; a deboarding that skips "performing" is stored
(history); the telemetry wind's change thresholds are 5° / 2 kt so a jittering wind can't make a parked airplane
write every second. After the fixes: 1,268 tests pass in debug and release, no warnings, qmllint clean.
**Deferred minors:** none.

**Unverified (no sim, or a grab can't click):** the telemetry wind and every MCP field (first read: heading, altitude,
mach-vs-knots, the mode words, the 777's FPA mode); Your Flight's summary filling a 4K window (needs Settle Up);
flight 11's summary map (Flights opens on the latest flight, so the San Diego bug wasn't reproduced; the guard is in
anyway); a step-climb tick on a real flight; how often a parked airplane writes telemetry now that the wind is in it
(it was about one line per 12 s); the seat-belt probe (the session's permission check refused even the
sim-closed test call, so it has only been parsed).

**On Dave's next flight he should see:**
1. BlockTime shows v0.21.0. N771CR's New Flight form offers 12 first / 42 business / 316 economy (the SQL below was
   run on his airline on 2026-11-30, backup `blocktime.before-777-cabins.db`).
2. Dispatch report: LOAD and PLAN the same height; the board's numbers appear only as each row's flip ends, with
   ECO FARES / BUS FARES / 1ST FARES / ATC FEES / MAINT FEES, and GRD CREW right under CABIN CREW.
3. The runway sent to SimBrief is the one the spoken ATIS names, the one most into the wind if it names several.
4. Header: TOC and TOD ticks at the plan's places, each jumping to where cruise or descent began and turning green;
   with a planned step climb, a step tick too. The pill sits 3 px lower. Flat gauges with a thin ring, a green fuel
   plan line, and LED-bar lamps.
5. In descent: ALTITUDE follows "descend altitude N feet"; ALTIMETER says "SET AT FL…". ARR GATE shows SI's gate even
   when it matches no stand.
6. The log has `autopilot_panel` lines when a window or a mode changes, and telemetry lines carry `wind_dir_deg` /
   `wind_kt`. If a heading looks off by a factor or a mach reads as knots, tell Claude.
7. After a landing on a runway with a displaced threshold (KSAN 27 has 1,808 ft), "past the threshold" is measured
   from the real threshold.
8. The debrief praises an autoland and doesn't call ATC's wind an inconsistency.
9. **The seat-belt probe, in cruise:** with the seat-belt sign on, run `powershell -File tools\si-setvar.ps1 -Value 0`
   and listen for 30 s for the cabin crew's "seatbelt sign off"; then `-Value 1` for "on". Tell Claude what was heard,
   and whether SI also announced it on its own.
10. At the gate, the log still has a telemetry line only every several seconds, not every second (the new wind
    fields).

The 777 cabin SQL (BlockTime closed; back up first with
`Copy-Item "$env:LOCALAPPDATA\BlockTime\blocktime.db" "$env:LOCALAPPDATA\BlockTime\blocktime.before-777-cabins.db"`;
settled flights keep their own `flight_cabin` rows):

```sql
BEGIN;
DELETE FROM airplane_cabin WHERE airplane_id = (SELECT airplane_id FROM airplane WHERE registration = 'N771CR');
INSERT INTO airplane_cabin (airplane_id, cabin_class, seats)
  SELECT a.airplane_id, v.column1, v.column2
  FROM airplane a, (VALUES ('first', 12), ('business', 42), ('economy', 316)) v
  WHERE a.registration = 'N771CR';
COMMIT;
```

**Waiting on Dave:**
1. D-281 (Proposed): the calls made while building, listed there.
2. Still open from the plan: does "Handling" keep its ledger name "Ground handling" on the Money page and the working
   panel (only the board says GRD CREW)? Answered 2026-11-30: "scroll automatically" does mean a scrollbar when
   needed; at MMUN he parked at SayIntentions' gate, whose numbering comes from SI's own TaxiTuner maps and rarely
   matches the sim's (he's building his own maps so the numbers match).
3. The seat-belt probe result (item 9); the R13 build waits on it.

**Next step:**
- Dave flies on 0.21.0 and reports; then milestone 18 (the money item) in a new session.

---

## 2026-11-29 — Milestone 17b planned: fixes from the first flights on 0.20.0

**Done:**
- Compared two draft fix plans for Dave's three flights of 2026-11-29 (flights 10–12: KSAN → MMSD on the 737,
  KMEM → KTPA and KTPA → MMUN on the 777). One was written by Claude Code, the other by another tool. Each draft's
  claims were checked against the code, the event logs and the database (read-only). Dave chose to keep Claude Code
  for the project and took the recommendations.
- Wrote the merged plan `docs/plans/2026-11-29-milestone-17b-fixes.md` (20 tasks, 0.21.0) in writing-plans' format.
  Logged D-266 to D-279, with status notes on D-105, D-179 and D-262. Added milestone 17b to the roadmap, and a
  CLAUDE.md rule that every plan uses the task format (D-279).
- Added the project skill `.claude/skills/flight-audit` (D-280). It runs post-flight audits with a coverage table
  and verified findings, using two read-only scripts for the logs and the database, and has a test case built on
  these three flights. `.gitignore` now tracks `.claude/skills/`. CLAUDE.md says audits and reviews favour
  thoroughness over speed.
- No app code changed.

**Working / verified (while comparing):**
- Displaced thresholds: every `airport_thresholds` line has `enable` 0 (KSAN 27 551 m), so none is used. No stored
  landing is wrong: flight 10 landed on MMSD 34, threshold 0, and its 1,036 m stands. The other tool's draft had this
  wrong.
- GSX: flight 10's catering went `requested` → `completed` with no `performing` and wasn't recorded.
- MMUN: `arrival_gate` has `gate` "" and `si_gate` "Terminal 2 Gate 18", so ARR GATE is blank.
- Flight 10's OFP shows the step-climb format (`KSAN/0350/LTO/0170`, a step down), so no sample plan is needed from
  Dave.
- Fuel (flight 12): 50,079 lb out, 18,878 lb in. Taxi out 1,889 lb against 1,400 planned for both taxis, airborne
  about 3.8% over plan.

**Unverified:**
- The summary map stuck on San Diego (flight 11) comes from Dave's screenshot. The code fits (KSAN is the map's
  starting centre, and `fitTrack` has no size guard), but it hasn't been reproduced. Task 9 checks it with `--grab`.
- SAPI `setVar` and `L:SIAI_SEATBELT_LIGHT` come from a partly readable docs page. Task 19's probe settles it.
- The flight-audit skill has never been run: Dave chose not to spend the usage, and will use it sparingly. Only its
  two scripts were checked, on flights 10–12. Its test case (`evals/audit-finds-known-bugs-2026-11-29`) is kept and
  holds only until milestone 17b lands.

**Waiting on Dave:**
1. The mockup picks (plan Task 1): the gauge ring width and face size, the lamp bar size and off grey.
2. After Task 16: run the printed SQL (backup first) to give N771CR 12 / 42 / 316 seats.
3. On the next flight, the seat-belt probe (plan, "On Dave's next flight", item 9).
4. To confirm the defaults: "Handling" keeps its name on the Money page; "scroll automatically" means a scrollbar when
   needed; at MMUN, was Gate 15 his choice or the same stand as SI's "Gate 18"?
5. Outside BlockTime, for the 777's INSUFFICIENT FUEL message: in SimBrief's 777 airframe set fuel factor P05 and taxi
   fuel 2,000 lb, and keep the alternate and the 45-minute reserve. The 777 burned 4–9% over plan airborne and
   taxied out with more than the 1,400 lb planned for both taxis. Leave the 737 alone: it burned under plan.

**Next step:**
- A new session executes `docs/plans/2026-11-29-milestone-17b-fixes.md` from Task 1 (`superpowers:executing-plans`).
  The two drafts (`docs/claude-milestone17-fix-plan.md`, `docs/antigravity-milestone17-fix-plan.md`) are untracked
  and not needed by the plan.

---

## 2026-11-28 — Milestone 17 built: the summary and the debrief restyled (0.20.0)

**Done** (plan `docs/plans/2026-11-28-milestone-17-summary-and-debrief.md`, fourteen tasks; D-261 to D-264):
- **The Flight Summary** as the canvas board `Summary`: the map with the track in altitude colours and BLOCK, FUEL
  USED and OUT · IN against the plan; the score card; "what this flight moved forward" (hours toward the next slot,
  milestones, cash, all as of that flight); the settled money on the dispatch report's ring and board, with an amber
  tag on each line that moved since dispatch and the reason in its working. The board flips in once on Settle Up.
- **The debrief page** as the board `Debrief`, in place of the summary: the score with how it was reached and the
  last-10 average, Claude's review with "…more" and its work-on chips, the checks as lamps under the six stages (click
  one for what was measured and what passes), the landing on a drawn runway with tiles and what the next star needs.
- **Milestones** (D-261): first and 5th/10th/25th/50th/every 100th arrival at an airport, smoothest landing in the
  type so far, best score so far; computed, never stored.
- **The touchdown on the runway** (D-262): the recorder reads each runway end's displaced threshold with a second
  facility request (`airport_thresholds`), logs the touchdown's distance past the threshold and its side of the
  centreline in `landing_runway`, and migration 14 (schema 14) stores them with the runway's name. Aim-point zone
  1,000–2,000 ft. Old flights keep NULL.
- **Local times on every screen** (D-264): Flights, the summary, the debrief, the dispatch report's plan time, the
  stage lines. Storage, the log and Claude's input stay UTC.
- The money card is shared with the dispatch report (`MoneyCard.qml`, `money_card_qml.h`).

**Working / verified:** debug and release build with no warnings; 1,209 tests pass in both; qmllint shows only
ReplayBar's old info line. Migration dry run with the release build on a scratch copy of Dave's airline: schema 13 →
14, `blocktime.before-schema-14.db` made, `foreign_key_check` empty, `integrity_check` ok, ledger total unchanged
($3,367,815). `blocktime-debrief` on flight 9 still prints score 88. `--grab` pictures of Flights' summary (1920×1010
and 1920×1900), the debrief page (opened by default for one grab, then restored) and the dispatch report on a scratch
planned flight (unchanged, "GENERATED 8:57 AM").

**Review (one fresh reviewer, one fix pass):** no critical issues; it agreed with every ruling. Fixed with tests that
failed first: a touchdown off the matched runway (a touch-and-go elsewhere, a wrong match) could log kilometres and
make `flight_landing`'s CHECK refuse the row, losing the whole debrief: `touchdownSpot` now measures only a point on
the runway and `landingFacts` drops an out-of-range value. The score card and the drawing now share one distance text
("at the threshold" for under 5 ft). The threshold fields got their own exception labels (no test: sim code).
**Deferred minors:** PAVEMENT record order assumed (primary, then secondary); `flightMilestones` reloads every
measurement per summary; a few look values hard-coded (aim-zone fill, the debrief's 300 px score column, the SINK
tile's 240); FUEL USED against taxi + enroute burn leaves out taxi-in fuel, so a flight flown to plan usually reads
amber; altitude bands use MSL, so taxiing at a high field reads "low"; `flight_landing.runway` is `''` on flights
measured before migration 14 though their logs have it; a few small helpers duplicated.

**Rulings while building** (in the plan's ledger; each a small call): `RunwayName::matched` (the plan's `runway` was
taken); the landing roll's first point stands in for a touchdown in replays; count words to "fourteen"; the G cap named
only when it cut the stars; Claude's input stays UTC (D-264 amended); one display zone, pinned to UTC in the tests; the
settled workings rebuilt from the stored block time (a rare $5-boundary miss falls back to the ledger's lines); a lone
first track point starts the next run; a lamp's result is "Passed" / "Missed · −6" with the measurement below; the
summary's side column goes under the map below 1,100 px; no touchdown dot on old flights.

**Unverified (no sim, no clicks in a grab):** the threshold fields themselves, Your Flight's summary stage and its
flip, and every click (ring and board selection, Debrief →, ← Summary, lamps, …more). On Dave's next flight he
should see:
1. BlockTime shows v0.20.0 and migrates (backup `before-schema-14`). Flights lists times as "9:22 AM", not "17:22Z".
2. At the gate, `events\between` (or the flight's file) has an `airport_thresholds` line for the origin and
   destination. A runway end with a displaced threshold (check the airport diagram) shows a non-zero `length_m` with
   a non-zero `enable`; the others 0. If every value is 0, they sit on the wrong end, or a `simconnect_exception`
   names a "thresholds: …" field, tell Claude.
3. After landing, `landing_runway` has `touchdown_past_threshold_m` and `touchdown_off_centreline_m`.
4. Settle Up: the map's track in red, yellow, green and blue; BLOCK and FUEL USED against the plan (FUEL USED likely
   amber by the taxi-in fuel); the score card's line ("Firm, 1.8 m left of the centreline, 1,180 ft past the
   threshold"); the hours bar, milestones and cash; the board flips in once; moved lines carry amber tags, and
   clicking one says why.
5. Debrief →: the score's working, the review with "…more", the lamps under the stages (click one), the landing with
   the dot in or near the 1,000–2,000 ft zone. ← Summary goes back.

**Closed (2026-11-29):** Dave approved every call made while building (D-265, the rulings above) and closed
milestone 17 before flying it; `main` is pushed. The next-flight list above still stands as unverified: the threshold
fields, the touchdown spot, Your Flight's summary stage and its flip, and the clicks.

**Next step:** fly on 0.20.0 and check the list above (Claude fixes what looks odd from the log); then milestone 18 (the
money item, D-216 to D-221) in a new session, starting with its short brainstorm.

---

## 2026-11-28 — Milestone 17 planned: the summary and the debrief restyled

**Done (with Dave, no code):**
- The plan: `docs/plans/2026-11-28-milestone-17-summary-and-debrief.md`, fourteen tasks: the spec; displaced
  thresholds from the sim; the touchdown on the runway; migration 14 (schema 14); the debrief's lamps, rules, score
  working and next-star line in core; every time on screen in local time; the track in altitude bands; the readouts, hours and cash as of the flight;
  milestones; the settled money with what moved since dispatch; `FlightListModel::summary`'s new parts; the shared
  money card and the summary restyled; the debrief page; docs, 0.20.0 and the review.
- D-261 (Dave): milestones now, at most three, computed from the database: the arrival count at an airport, the
  smoothest landing in the type so far, the best score so far.
- D-262 (Dave): the touchdown's distance past the real (displaced) threshold, read from the sim with a facility
  request of its own and stored from 0.20.0 on; the aim-point zone 1,000–2,000 ft.
- D-264 (Dave, after the plan was first written): every time shown in the app is the PC's local time, dates too;
  today the Flights list, the summary, the dispatch report's plan time and the stage lines still show UTC.
- Found while planning: the sim's runway LENGTH includes displaced thresholds; the RUNWAY facility has
  `PRIMARY_THRESHOLD` / `SECONDARY_THRESHOLD` children (PAVEMENT: `LENGTH`, `WIDTH`, `ENABLE`), never read yet. The
  stored landing has only the roll's average centreline offset, unsigned, and no runway name.

**Unverified:** the threshold fields' values and the order the PAVEMENT records come in (Dave's first flight on
0.20.0 checks them, the plan's Task 14 step 4).

**Dave's call:** D-263 (Proposed), the plan's calls: altitude colours by share of the highest altitude; settled
workings worked out again, not stored; how "what moved" is worded and tagged; the readouts against SimBrief's taxi +
enroute burn; hours and cash as of the flight; touchdown words; the lamps' short names and rule texts; the drawing's
scale; "No debrief for this flight".

**Next step:** build milestone 17 from the plan, in a new session (D-121).

## 2026-11-28 — Milestone 16b built: one log file per flight, Start Recording (0.19.0)

**Done** (plan `docs/plans/2026-11-28-milestone-16b-flight-logs.md`, revised with Dave before building: the split by
hand, not app code; block out keeps D-250's rule):
- D-257: each passenger's fare is rounded to $5 (business and first from the exact economy fare), so the working reads
  "140 passengers × $160" and the line needs no rounding of its own.
- D-258: a click in the ring's centre goes back to the dispatch report's summary; the selected line's working says so.
- D-237, D-253, D-259: `EventLog` writes each flight to `eventslightslight-<marker time>-p<planned>.jsonl`, from
  `flight_accepted` to `flight_finished`, and everything else to `eventsetweenetween-<day>.jsonl`. A restart
  reopens an unfinished flight file; Start Recording with a flight still open ends it (`next_start`); a flight
  accepted at block out first gets the between lines since the last flight's end. Settling, the debrief, the replay,
  Flights, the open-flight check and deboarding read the flight's own file (`src/flight_logs.h`).
- Accept flight is now **Start Recording**. Done for now, At Gate Turnaround and Cancel (after Start Recording) write
  `flight_finished`; with GSX deboarding unfinished the first press only warns, the same button again goes ahead.
- D-236's rules for flights with a marker, which the plan had missed: the replay starts 30 s before the first GSX
  request, beacon on or block out after Start Recording; a retry starts after its interrupted attempt.
- **The hand split** (`docs/notes/event-log-layout.md`): Dave's 8 daily logs → 18 flight files (BlockTime-dev: 17;
  the three fixtures too), each from 30 min before block out, ending with an added `flight_finished` `split`. The
  daily logs are unchanged (SHA-256 checked).

**Working / verified:** debug and release build with no warnings; 1,128 tests pass in both; qmllint shows only
ReplayBar's old info line. On Dave's real split files the 0.19.0 `blocktime-debrief` prints exactly what 0.18.1
printed from the daily logs for all nine settled flights (94, 94, 82, 88, 100, 74, 94, 86, 88); Flights finds the
same 18 flights and 18,285 track points; flight 9's replay opens (grab on a scratch copy).

**Review (one fresh reviewer, one fix pass):** two Critical bugs, both only when Start Recording is forgotten, fixed
with tests that failed first: a flight accepted at block out has its marker after its flight id (the release), so
`flightLogFor` didn't find its file and it would have settled with no debrief, replay or review (files started up to
an hour after the release now count); and the lead-in was read after the new file existed, so it would have copied
every between line ever written. **Deferred minors:** the replay of a flight accepted at block out opens 30 s before
block out, skipping its copied pre-flight; a failed lead-in write leaves an orphan file (disk failure only); the
marker's telemetry snapshot can precede a held marker (failure only); `lastLogLine` reads a whole file;
`replayLogAvailable` reads a file's text on the GUI thread.

**Unverified (no sim, no clicks in a grab):** the ring's centre click, the Start Recording button, the warning under
the summary's buttons, and the first flight recorded into its own file. On Dave's next flight he should see:
1. BlockTime shows v0.19.0; Flights lists the same flights with their tracks; flight 9's Replay works.
2. The fares on the dispatch report read in whole $5 per passenger.
3. Clicking a line, then the ring's centre, brings back the profit summary.
4. The green button reads **Start Recording**; pressing it logs "STARTED RECORDING" and makes a new file in
   `eventslights`.
5. With GSX deboarding still running, Done for now warns under the buttons; the same button again closes the summary
   and logs "STOPPED RECORDING". With deboarding finished, one press does it.
6. The new flight appears in Flights and replays from 30 s before its first GSX request, beacon or block out.
**0.18.1 must not be run again:** its lines would go only to the daily logs.

**Then (D-260, Dave's answer to the review's I1):** closing BlockTime on the summary writes `flight_finished`
`app_closed` before the recorder stops, so the next start is clean; before block out the flight's file stays open. A
deboarding still running then isn't part of the flight, with no warning. Only a crash after block in leaves a flown
flight's file open. 1,130 tests in debug and release. On the next flight: close BlockTime on the summary and reopen
it; the flight's file in `events\flights` ends with `"reason":"app_closed"` and the next lines go to `events\between`.

**Closed (2026-11-28):** Dave approved every decision that still had Proposed parts (D-059, D-082 to D-084, D-089,
D-119, D-137, D-144, D-158, D-192, D-198, D-199, D-226, D-252 to D-256, D-259), including D-257's business and first
fares, D-258's hint and cursor and D-259's calls. Milestone 16b is closed and `main` is pushed.

**Next step:** milestone 17 (the summary and the debrief restyled) in a new session.

---

## 2026-11-28 — After the KBFI → KPDX delivery: altimeter in seconds, route line, DEST ALTIMETER (0.18.1)

**Looked at first (flight 9, N818SX's delivery, flown on 0.18.0):** the money, the accepted breakdown and the log are
right. Claude's review blamed a "sim weather mismatch" for the destination altimeter: the check read the altimeters
60 s after the transition level, Dave set the right QNH (30.17) 84 s after, and the check stored "8.5 hPa off".
`addedfuel` is in thousands, as assumed: `addedfuel: 2` gave SimBrief's EXTRA 2,000 lb (closes milestone 16's
unverified item). The autopilot stayed on through touchdown because Dave flew an autoland.

**Done** (plan `docs/plans/2026-11-28-altimeter-and-route-line.md`):
- D-254: check 9 stores `destination_baro_late_s`, the seconds until both altimeters match the destination ATIS
  (≤ 60 s), in migration 13 (schema 13). Old flights keep their hPa and the old rule; flight 9 stays at 88. Fixture
  `tests/data/flight-kbfi-kpdx/`.
- D-255: the header's route line is flat, with fixed dots every 10 px that the flown line covers, and the flown line
  and airplane glide over 1 s like the needles.
- D-256: DEST ALTIMETER in Cruise (third row, Dave's choice) and in Climb once the destination ATIS is in.
  `within_200nm` now fires on the first airborne sample within 200 nm, so a flight under 200 nm gets the destination
  ATIS just after liftoff instead of at top of descent.

**Working / verified:** debug and release build with no warnings; 1,090 tests pass in both; qmllint shows only
ReplayBar's old info line. `blocktime-debrief` on flight 9: "Destination altimeter: 1 min 24 s after the transition
level", score 88. Migration dry run with the release build on a scratch copy of Dave's airline: schema 12 → 13,
`blocktime.before-schema-13.db` made, `foreign_key_check` empty, `integrity_check` ok, ledger total unchanged
($3,575,020), the old parts kept. `--grab` of the replay at 0:20 and in cruise: the flat line, the dots, the TOD
tick. A 1× replay in cruise uses 0.42% of the machine (6.7% of one core).

**Review (one fresh reviewer, one fix pass):** short hops would have shown "200 nm from destination" under Cruise at
liftoff and given Claude the same untrue line; now "Within 200 nm of destination" under the stage it came in, once,
and "within 200 nm of the destination" in the timeline. The test for the ATIS before the latest now really exercises
it (checked by breaking the window). Specs' wording aligned. 1,093 tests in debug and release.
**Deferred minors:** no "not checked" when a flight has no altimeter lines at all (the block-out snapshot always
logs one); in a replay seek backwards the marker glides back for a second ahead of the already-shortened line.

**Unverified:** the glide itself (a still can't show it) and the Cruise panel's third row (the replay window's grab
stops above the panel). On Dave's next flight he should see:
1. Start BlockTime: it migrates (backup `before-schema-13`).
2. The header's line is straight; past the airplane the dots stay still while the coloured line covers them; the
   airplane slides smoothly from second to second (plain in a 10× replay).
3. On a hop under 200 nm: the destination ATIS in the feed within a few seconds of liftoff, and DEST ALTIMETER
   (`30.xx inHg`, `SET AT TL`) as the last readout in Climb. In Cruise it's on a third row after DEST ATIS.
4. In the debrief, the destination altimeter reads "Set by the transition level" or "N s after the transition level".

**Dave's call (Proposed in D-254 to D-256):** setting from ATC counting from when the ATIS arrives; 10 px dots;
DEST ALTIMETER only once in during Climb; `within_200nm` on the first airborne sample (a restart mid-flight inside
200 nm logs it again).

**Next step:** milestone 16b (one log file per flight, D-253) in a new session.

---

## 2026-11-28 — Start Recording and an end marker for 16b (D-253)

**Done:** a design talk after milestone 16, written up as D-253 (no code). Dave asked whether the pre-flight is part
of the flight: it is when he presses Accept (the marker is written then), but a flight accepted at block out (D-250)
would lose its pre-flight once 16b's readers start at the marker. Dave's answer: an explicit end, as VA trackers have.
- Accept flight becomes **Start Recording** in 16b (the log line stays `flight_accepted`).
- **Done for now** and **At Gate Turnaround** write `flight_finished`; the next Start Recording or a cancel writes it
  if he didn't. The flight's file closes there, not at the end of deboarding (D-237's end superseded).
- A flight accepted at block out starts right after the last `flight_finished`.
- Ending while GSX deboarding is unfinished warns first under the buttons; a second press goes ahead and the
  deboarding is lost for that flight (its lines stay in the log).

**For Dave to confirm (D-253's Claude details):** the marker's `reason` values; a cancel writing it too; the first
flight after 16b falling back to D-177's start when there's no `flight_finished` yet; the feed's text following the
new button name.

**Next step:** milestone 16b in a new session, with D-253 in its plan.

---

## 2026-11-27 — Milestone 16 built: dispatch on Your Flight (0.18.0)

**Done:** the whole plan (`docs/plans/2026-11-27-milestone-16-dispatch.md`, eleven tasks), then a fresh reviewer on the
milestone's diff and one fix pass.
- Migration 12 (schema 12): the accepted breakdown (`accepted_breakdown`, its lines and their quantities), linked to
  the planned flight and moved to the settled flight at settlement; `additional_fuel_lb` on both flight tables.
- Fully loaded (passenger and cargo flights), Change flight (before Accept; drops the imported plan), extra fuel sent
  to SimBrief as `addedfuel` in thousands.
- The import check: passengers exactly, cargo within max(100 lb, 1%) against `freight_added`, flight number; a refusal
  says what to regenerate and changes nothing.
- The report's numbers in core (board rows and 20-tile text, ring slices, workings, what a re-import changed) and
  `settleAccepted`: only pilots, cabin crew, maintenance and fuel are worked out again at block in, at the locked rates.
  A fuel line with nothing to add shows at $0 and is never posted.
- `flight_accepted` in the log: written by the app at Accept (with cockpit and telemetry snapshots), or by the recorder
  just before `block_out` for a flight with a plan but no Accept (D-250). No plan, no target: not recorded.
- One stage for Your Flight (`YourFlightStage`), a `FlightSource` for the header, Pre-Flight and in-flight panels,
  `SettlementCoordinator` (plain C++), `YourFlightModel` (was PlannedFlightModel) and `DispatchModel` (was
  NewFlightModel). The planned flight panel, New Flight's dialog and `PlannedFlightDisplay` are gone.
- QML: Your Flight (Live renamed), the form, the report (ring, split-flap board, working, load, plan), View Dispatch
  Report (overlay), Settle Up. `--fly <registration>` opens the form at startup, for grabs.
- Review fixes: Accept needs a readable rates.yaml and block out stores nothing without it (the defaults are never
  locked in); Fleet's Fly clears a summary that's showing; Cancel flight asks first.

**Working / verified:** debug and release build with no warnings; 1,080 tests pass in both; qmllint shows only
ReplayBar's old info line. Migration dry run with the release build on a copy of Dave's airline: schema 11 → 12, the
backup `blocktime.before-schema-12.db` made, `foreign_key_check` empty, `integrity_check` ok, all 33 old tables
unchanged, ledger total unchanged ($3,581,060). The copy's unaccepted N818SX delivery (KBFI → KSAN) opens on its report:
a loss ring, no fares row. `--grab` pictures at 1920×1010 of the empty form, the pre-filled form, the report before and
after import, the accepted dashboard with View Dispatch Report, and the 1300-px window (the working wraps under the
ring); the replay still plays.

**Unverified:** anything that needs a click (the flip running, hover lift, selecting a line, the popup, Cancel's
confirmation) and anything that needs the sim (the marker at Accept in a real log, settling from accepted lines on a
real flight). `addedfuel`'s unit (thousands assumed). On Dave's next flight he should see (one MSFS session):
1. Start BlockTime: it migrates (backup `before-schema-12`). Your Flight opens on XLY 814 KBFI → KSAN (N818SX's
   delivery): a red ring with "Loss" in the centre, no fares row, the plan card filled. Accept is green.
2. Click Fuel on the board: the working reads "17,234 lb block fuel / − 0 lb on board / = 17,234 lb added × $41 / 100
   lb / Price locked when you dispatched". Hover a slice: it lifts with a tag. Click it: the centre shows that cost.
3. Accept flight: the header and Pre-Flight appear; View Dispatch Report opens the report over the dashboard; its
   Cancel flight asks first (press Keep it).
4. Fly the delivery. After block out the popup has no Re-import. After block in, Settle Up shows the summary; its
   pilots and maintenance follow the real block time and fuel is the fuel added.
5. At Gate Turnaround: the form for N818SX at KSAN. Pick a destination, try Fully loaded (the loads fill up) and back,
   type 1000 in extra fuel, Dispatch: the report shows "+1,000 lb extra fuel", empty value tiles and an empty ring.
6. Open SimBrief: the page is filled with the passengers, cargo and **extra fuel: check SimBrief shows 1,000 lb of
   extra fuel** (if it shows 1 lb, `addedfuel` is in pounds: tell Claude). Generate, then Import: the money flips in
   row by row, once; the badge shows the OFP's EXTRA.
7. In SimBrief change the passengers, Generate, Re-import: refused, "SimBrief has … passengers … Open SimBrief to
   generate it again with this flight's loads.", nothing on the report changes. Regenerate with the right loads.
8. Change flight (before Accept): change the flight number, Save changes: back on the report, the plan dropped.

**Deferred minors from the review:** Change flight on a fully loaded flight shows "Random loads" chosen; the centre's
"the whole circle" for an income line is wrong with several fare lines or on a loss; clicking a row or slice mid-flip
cuts the flip short; the report re-reads the accepted breakdown on every change and the view parses the whole OFP on
every read; the Accept marker waits in memory until the recorder drains it (a quit in that window leaves no marker,
which matters once 16b's readers start from it).

**Dave's call:** D-252 (Proposed), the calls made while building: the $0 fuel line; a delivery's board without a fares
row; two-decimal hours; a re-import after Accept repriced at the locked rates; accepted flights settling without
rates.yaml (but Accept needs it); the block-out marker from the recorder; dispatch shown only while the header is
hidden; the character-cycling flip; the empty form pointing at Fleet; "Load in at <gate>" gone before Accept; `--fly`;
Fly clearing a summary; Cancel asking first; 0.18.0.

**Next step:** milestone 16b (one log file per flight) in a new session, from `docs/roadmap.md`.

---

## 2026-11-27 — Milestone 16 planned: dispatch on Your Flight

**Done (with Dave, no code):**
- D-250: no remembered routes (they wait for rotations and can be filled in from the stored OFPs, which keep
  `general.route` and `api_params.route`). The per-flight log files move to a new milestone 16b. Block out accepts a
  flight that has a plan but wasn't accepted. `dispatch.md` and the roadmap updated.
- Found in Dave's stored OFP: `api_params` echoes the dispatch form (with SimBrief's own route when none is sent),
  `fuel_extra.bucket` has the EXTRA fuel, `weights.freight_added` is the cargo without bags, and
  `general.flight_number` is there.
- The plan: `docs/plans/2026-11-27-milestone-16-dispatch.md`, eleven tasks: migration 12 (the accepted breakdown,
  extra fuel), fully loaded and changing a flight, the SimBrief check, the report's numbers, the `flight_accepted`
  marker, settling from the accepted lines, `YourFlightStage` and `FlightSource`, `DispatchModel`, the QML, the page,
  then docs and the review.

**Unverified:** `addedfuel`'s unit (thousands assumed, like `cargo`). Dave's first dispatch with extra fuel settles it.

**Dave's calls:** the plan approved; D-247 (milestone 15b's build-time calls) and D-251 (the plan's calls)
confirmed.

**Next step:** build milestone 16 from the plan, in a new session (D-121).

---

## 2026-11-27 — The window reopens where it was closed (D-249)

**Done:**
- `window_placement.h/.cpp` (core: the `window.json` file, tested) and `window_placement_win.cpp` (the app: Windows'
  `GetWindowPlacement` on close, `SetWindowPlacement` twice before showing). Main.qml is created hidden and app_main
  shows it. Notes in `docs/notes/qt-setup.md`.

**Working / verified:**
- With the debug build on this machine's three monitors (4K main, 1080p left at other scaling, 4K right): a normal
  window on the left monitor and one on the main monitor reopen at exactly their saved rectangle; maximized on the
  right or left monitor reopens maximized there; a rectangle on no monitor opens centred on the main one; no file opens
  as before. `--grab` still works. 1,026 tests pass, no warnings.

- Dave's first try showed nothing remembered: his release `BlockTime.exe` was built at 2:17 PM, before the change
  (only the debug build had been rebuilt). Release rebuilt at 5:45 PM and checked the same way with `--data-dir` on a
  scratch copy: it reopens on the left monitor at the saved rectangle. Rebuild release after app changes, not just debug.
- Fixed from Dave's screenshot: a Fleet card with a leg line ("XLY 814 · KBFI → KSAN") pushed its buttons past the
  card's bottom edge. The leg line's room is now kept on every card and cards are 192 px tall (were 176), so all cards
  and empty slots stay one height.

**Unverified or broken:**
- Dave checked the release build on 27 Nov 2026: the window reopens where it was closed (side monitor, maximized,
  restore size), the Fleet card with a leg fits, and the small-window aircraft screen holds its hold bars: "flawless".
- Closing while minimized is covered by a unit test only.
- A snapped window (Win+arrow) reopens at its size from before the snap.

**Next step:**
- Milestone 16 (dispatch) in a new session.

## 2026-11-27 — Dave checked 0.17.0 at three window sizes

**Done:**
- Dave's screenshots (`debug/screenshots/`, not committed) show Live, Flights, Fleet, Add Aircraft, the aircraft screen
  and the replay window in a small window, maximized at 1920×1080 and maximized on 4K. D-248: the target is a maximized
  1920×1080 window; smaller may scroll, 4K only has to stay usable.

**Working / verified:**
- Add Aircraft in `--demo` says there's no key, as it should. In the real app Dave leased N818SX (737-800
  All-economy, factory delivery from KBFI) from a real SimBrief screenshot with no corrections: Claude's reading of the
  page works. Its delivery flight to KSAN was planned from the card's Fly Delivery.

- Fixed the two overflows Dave's small-window shot showed on the aircraft screen: the hold bars (now one `HoldBar.qml`,
  shared with Add Aircraft) wrap their label to two lines and never get narrower than their longest word, and a long
  value wraps beside its label instead of covering it. Checked with `--grab` at 1100×600 and 1920×1010; the
  1920×1080 look is unchanged.

**Unverified or broken:**
- N916SX still shows Base type "—": no screenshot read for it yet.
- `ScreenshotDrop.qml`'s paste Shortcut logs a Qt warning at startup ("Only binding to one of multiple key
  bindings"); harmless, Ctrl+V works.

**Next step:**
- Milestone 16 (dispatch) in a new session.

## 2026-11-27 — Milestone 15b built: Fleet (0.17.0)

**Done:** the whole plan (`docs/plans/2026-11-27-milestone-15b-fleet.md`, nine tasks), then a fresh reviewer on the
milestone's diff and one fix pass.
- Supported aircraft ship as `data/aircraft/*.yaml`, copied next to the exe (D-243); `catalog.yaml` is no longer read.
- Slots: 2, +1 per 10 h, at most 20 (D-240).
- Migration 11 (schema 11): fleets dropped; registration, SimBrief ID and flight number unique among airplanes in the
  fleet; `airplane_simbrief`, `instant_delivery` (+ lines) and `lease_refund`. `airline.yaml`'s `fleets` and
  `airplanes` are ignored.
- Leasing in the app from a SimBrief reading, with factory or instant delivery (Delivery fee per nm in place of
  fuel); return with a refund; re-reading a screenshot; all in single transactions with the checks repeated inside.
- Claude reads the screenshot (structured output, `claude-opus-5-5`); `blocktime-airframe.exe` does the same from
  the command line.
- Screens: Fleet as the slots screen (cards with Fly / Fly Delivery / Continue Flight and Manage), Add Aircraft, and
  the aircraft screen (New screenshot, Return airplane).
- Review fixes: a 0 value, a single-layout seat change and a failed return now say why; the refund is integer
  arithmetic.

**Working / verified:** debug and release build with no warnings; 1,021 tests pass (release run before the review
fixes: 1,018). qmllint: only ReplayBar's old info line. Migration dry run on a copy of Dave's airline with the release
build: schema **9 → 11 in one start** (Dave's real airline hasn't run 0.16's migration 10 yet), the backup
`blocktime.before-schema-11.db` made, `foreign_key_check` empty, `integrity_check` ok, every table's rows equal except
the new ones and `fleet`, the ledger total unchanged ($3,816,060), N814SX and N916SX identical apart from `fleet_id`.
`--grab` pictures of Fleet, Add Aircraft and the aircraft screen on a scratch copy look like the mockups.

**Unverified:** no real screenshot has been read yet (none was in the repo), so the prompt and the base types are
untested against SimBrief's page. No sim test needed: nothing here talks to the sim. Steps for Dave:
1. Start BlockTime. The first start migrates the airline (two backups: `before-schema-10` and `before-schema-11`).
   Fleet shows two cards (BBJ2, 777-300ER), "3 / 20" slots at 10.5 h, one empty slot, locked tiles from 20 h.
2. Take a screenshot of N814SX's SimBrief airframe page (Win+Shift+S) and run
   `blocktime-airframe.exe <file>`: every value should match the page; Base Type BBJ2.
3. Fleet → N814SX → Manage: Weights says "No screenshot yet". New screenshot → paste: the changes list shows the
   values that weren't stored before (Empty, MZFW, MTOW, Max fuel, Max cargo); Save. Weights now says "SimBrief ·
   read 27 Nov 2026". Same for N916SX (its Base Type should be B77W; if not, tell Claude so the file is fixed).
4. An empty slot → Add Aircraft with a test airframe → instant delivery to an airport: check the lines and "Cash
   after", then Cancel (or Lease and return it to see the refund on Money).

**Deferred minors from the review:** Add Aircraft's fields lose Tab focus after each edit (typing path only);
instant delivery reads `rates.yaml` once at start; `blocktime-airframe` doesn't print an unreadable answer; a $0
delivery line isn't dropped (under 0.3 nm); a re-leased registration can pick up the old lease's last parking spot;
README doesn't say to edit the repo's `data/aircraft` (the build overwrites the exe's copy); a free-flight number
can't be changed after a lease; the aircraft screen says nothing if a picked file can't be opened; a return
confirmation left open past midnight UTC shows yesterday's refund.

**Dave's call:** D-247 (Proposed): Claude's build-time calls — a missing Weight Units accepted; a return refunds only
a charged month; the lease's cash check is the whole ledger; `instant_delivery` keeps the factory and airport; each
aircraft file names its factory; BBJ2's base type is BBJ2; refusals in words before the database's checks; 0.17.0.

**Next step:** milestone 16 (dispatch) in a new session, from `docs/dispatch.md`; Fly on a Fleet card points at the
dispatch form instead of New Flight.

---

## 2026-11-27 — Milestone 15b designed: Fleet (decided, not built)

**Done (in chat with Dave, no code):** a brainstorm of the fleet before milestone 16. The design is `docs/fleet.md`,
with the chosen mockups in `docs/mockups/fleet/` (open the HTML files in a browser). Decisions D-239 to D-246; D-076,
D-087, D-092, D-097, D-100 and D-131 marked superseded where they changed. Roadmap: milestone 15b goes before 16.
- Slots: 2, +1 per 10 h, at most 20 (D-240).
- Fleet becomes the slots screen: the airline as a character sheet, a card per airplane with Fly and Manage, the
  glyph green / amber / grey, rotation and journey borders for later (D-241). The table goes.
- Add Aircraft: a SimBrief airframe screenshot read by Claude; seats must match a layout; holds take SimBrief's Max
  Cargo in the layout's shares; factory or instant delivery (D-242, D-245). The aircraft screen with New screenshot
  and Return with a refund.
- Supported aircraft as shipped files in `data/aircraft/` (D-243); fleets dropped (D-244); migration 11.
- A fresh reviewer read the design as a builder; its three questions were settled (instant delivery's fuel became a
  Delivery fee by Dave; re-leasing and registrations by Claude, D-246).

**Dave's call:** the design approved as written, with Claude's calls in D-246.

**Next step:** milestone 15b's implementation plan (`docs/plans/`), then build it.

---

## 2026-11-27 — Fix step 3: groundwork for dispatch and the money item

**Done:** step 3 of the review's fix order (plan `docs/plans/2026-11-27-fix-step-3.md`), all but its item 4, which
belongs inside milestone 16.
- D-223 (4.1): once a plan is in, the preview's fuel line is the fuel to add (ramp fuel − fuel on record, ≥ 0), which
  is what settlement charges. A replay's estimate uses the fuel on record at that flight's block out.
- 4.3: `PriceInput` carries raw facts and `pricePreview` works out the block time and fuel; a test checks New Flight's
  preview equals the planned flight's for passenger, delivery, VIP and charter flights.
- 4.4: each money line carries its working (quantities × rate / basis), the amount is computed from it, and
  `workingText()` formats it ("2.5 h × 2 pilots × $250"). One adapter, `moneyLinesToQml`, replaces three copies; Live's
  estimate passes income and costs apart.
- 1.5: rebuild migrations run with foreign keys off and must pass `foreign_key_check` before committing.
- 2.1: migration 10 (schema 10) turns flight kinds and return reasons into lookup tables (`flight_kind`,
  `return_reason`), rebuilding `airplane`, `planned_flight` and `flight`.
- Code review (a fresh reviewer on the diff): nothing Critical or Important. The reviewer checked migration 10
  against migrations 2–6 column by column and simulated the reordered arithmetic: no $5-rounded amount changes.
  Minor points left for later: a schema-equality test for rebuilds; the invariant test's multiplication order; hours
  to one decimal can visibly disagree with the amount; the fuel working can't show "ramp − on board = added" yet
  (both noted in D-238 for the dispatch milestone); the ATC working has no "/ nm"; fuel could be priced in integer
  cents.

**Working / verified:** debug and release build with no warnings; 995 tests pass in both. qmllint: the same one info
line. Migration 10 run by the release build on a copy of Dave's airline: the backup `blocktime.before-schema-10.db`
was made first, all 28 tables identical before and after, `foreign_key_check` empty, `integrity_check` ok, and Fleet
shows the same two airplanes.

**Unverified:** Live's estimate panel wasn't seen on screen (it shows only before departure, and neither `--demo` nor
a replay reaches it); a Qt test covers it. On your next flight you should see:
1. The app starts normally; `%LOCALAPPDATA%\BlockTime` gains `blocktime.before-schema-10.db` (the backup).
2. Before the plan is imported, Live's estimate says "Total + fuel", as before.
3. After Import, the fuel line is the plan's block fuel less what the airplane has on record, not the en-route burn,
   so on a leg where the tanks are low it's larger than before; the settled fuel line at block in should be close.
4. The income lines are green and the costs white, in the same order as before.

**Dave's call:** D-238 accepted the same day, Claude's calls in this step:
- No shared builder for the money inputs; the agreement test guards the two copies instead.
- How the working is stored and shown (rates in whole dollars when they can be, quantities to one decimal).
- Migration 10 leaves family, role and the monthly lease as they are (the lease waits for D-219 in fix step 4).

**Next step:** milestone 16 (dispatch on Your Flight) in a new session: its plan from `docs/dispatch.md`, including
the review's item 3.4 (`LiveStage`, the `PlannedFlightModel` split, the accepted state, 4.6 and 4.7) and D-222's
stored accepted lines.

---

## 2026-11-27 — Accept marks a flight's start; one log file per flight (decided, not built)

**Done (in chat with Dave, no code):**
- D-236: Accept writes `flight_accepted` with a snapshot, and the flight's lines start there. The replay starts 30 s
  before the first GSX request, beacon or block out after it. Doors don't count, because GSX can cycle them.
  Supersedes D-177 and D-178 from milestone 16.
- D-237: each flight gets its own log file from Accept to the end of deboarding, written by the recorder. Lines
  outside a flight go to a daily file. A one-time splitter copies the old daily logs, which stay untouched.
- Both added to milestone 16 in the roadmap, `dispatch.md`, and pointers in `recorder.md` and `replay.md`.

**Dave's call:** the debrief's lead-in starts at Accept too (in D-236), for flights settled from milestone 16 on.

**Open for milestone 16's plan:** file names and folders; how the splitter runs.

**Next step:** unchanged, fix step 3.

---

## 2026-11-27 — Brainstorm: dispatch, the summary and the debrief designed

**Done (a brainstorm in chat with Dave, no code):**
- Designed dispatch on **Your Flight** (Live renamed), the **dispatch report**, the **flight summary** and the
  **debrief**: `docs/dispatch.md`, decisions D-233 to D-235, mockups on the design canvas
  https://claude.ai/artifact/N81DAojKWXThKyjb9itke7 (boards `Final`, `Summary`, `Debrief`).
- The money direction from the same brainstorm (D-214 to D-221) was committed with the review.
- **Numbering fix:** D-233 and D-234 were first committed (in 7f4fb1a) as a second D-222 and D-223, written while the
  review session was numbering its own; renumbered. D-222 and D-223 are the review's (accepted money locked; the
  preview's fuel). D-233 now says how a re-import after Accept works with D-222.
- Pointers added in `design.md` §13.1 and §13.7 and `debrief.md` §6 to the redesign; `dispatch.md` linked from
  `docs/README.md`; the roadmap's item 2 marked designed.

**Unverified:** nothing built.

**Claude's calls, confirmed by Dave the same day (`dispatch.md`, "Calls made by Claude"):**
- Copy route moves to the dispatch report's plan card.
- A losing flight's ring: the circle is the costs, "Loss" in red in the centre.
- Re-import after Accept replaces the accepted breakdown without asking again.
- Cargo tolerance on import: about 1% or 100 lb.
- Milestones on the summary are new work: which ones, and in the dispatch milestone or later.

**Next step:** the review's fix step 3 (groundwork for dispatch), then the dispatch milestone's plan from
`docs/dispatch.md`.

---

## 2026-11-27 — Fix step 2: make block in fast

**Done:** step 2 of the review's fix order (plan `docs/plans/2026-11-27-fix-step-2.md`), measured before and after.
- 5.1 (D-230): a flight's lines are read from the file with its block out, and lines before the 30-minute lead-in
  aren't parsed. Settling reads the log once; Claude's review gets the same lines instead of reading 30 files again.
  The latest flight on Dave's logs: 855 ms → 70 ms, read once instead of twice. All 17 of Dave's flights read back
  identically to the old reader.
- 5.2 (D-231): every regex in the ATC, clearance and ATIS readers is built once, and the ATC card reads each message
  once. The KSAN–KSJC fixture's 54 messages: 78 ms → under 1 ms.
- 9.1 (D-232): the needles glide only while the in-flight panel shows. CPU in a 1× replay with the 1 s glide: 4.7–6.2%
  of one core at cruise, 0.30–0.39% of the machine (inside the 1% budget, as D-205 measured), so the glide stays 1 s.
  A 400 ms glide would be 3.4% of a core; none, 2.0%.
- Code review (a fresh reviewer on the diff): nothing Critical or Important; the reader matches the old one in every
  case that can occur. Minor points taken: a test pins the writer's line form the fast path relies on, and comments
  on the one-block_out assumption and the ATC cache's validity. Not taken: making the namespace-scope regexes lazy (a
  bad pattern would crash every test binary at start, so it can't reach Dave unseen).

**Working / verified:** debug and release build with no warnings; 977 tests pass in both (one skipped as before).
qmllint: the same one info line. A release replay (`--replay last --at approach --grab`) draws the panel as before.

**Unverified:** nothing to fly for. On your next flight you should see the summary appear at block in without the
window pausing, and Claude's review arrive as before. The visibility gate's saving before block out didn't show in a
replay (nothing moved the needles there), so it's unmeasured.

**Dave's call:** keep the 1 s glide (D-232 accepted), after seeing the 400 ms and no-glide measurements.

**Next step:** fix step 3, groundwork for dispatch and the money item. Its first item, Dave's calls on 4.2 and 4.1, is
already answered (D-222, D-223).

## 2026-11-27 — Fix step 1: protect what can't be undone

**Done:** step 1 of the review's fix order (plan `docs/plans/2026-11-27-fix-step-1.md`), after Dave's answers to the
review: accepted money locked (D-222, built with dispatch), the preview's fuel is the fuel to add (D-223, fix step 3),
event logs kept and the "30 days" statements corrected (D-224), the fix order approved (D-225).
- 1.1: development never writes to the real airline (D-226). The debug build uses `%LOCALAPPDATA%\BlockTime-dev` (a
  copy made on its first run); `--demo` and `--grab` use a scratch copy in `%TEMP%`, deleted at exit, and record
  nothing; `--data-dir` picks any folder.
- 1.5 (part): a `VACUUM INTO` backup, `blocktime.before-schema-N.db`, before any pending migration.
- 1.2: a flown flight that hasn't settled can't be cancelled; Live says "Flown, waiting to settle: …"; the minute tick
  retries; settlement reads every log file from the planned day on (D-228).
- 1.3: settlement fails if the debrief's savepoint lost the transaction (a test reproduced a money line posted outside
  it).
- 1.4: cash, fleet and hours read errors stop the lease run; flights settle before leases at start and on the tick.
- 1.6: tolerant JSON readers (`src/json_fields.h`) in the debrief measurement, the in-flight panel and the lamps; why a
  flight settled without its debrief goes to `errors.log`. 3.4 (small part): the bridge's dump can't throw, and the
  recorder thread and the GUI's flight-event handling catch exceptions.
- 1.7, 1.8: every flight event through the outbox; held events or an unwritable log folder show in Live's banner
  outside `--dev`; the log folder is retried every 5 s (D-227).
- 1.9: closing mid-flight asks first (D-229).
- 1.10, 6.1: `EventLog` round-trip tests (write, torn line, key order, bad UTF-8, read back through the three
  readers); settlement reads block events through `blockEventFromJson`, and its tests build lines with `toJson`; the
  real-log settle test checks money, fuel and times.
- 1.11: Claude's review shows a re-logged ATC exchange once, with its last content. 1.12: `secondsUntil` stops at the
  window's end (applies to flights settled from now on; stored ones are never re-measured).

- Code review (a fresh reviewer on the diff): nothing Critical; eight Minor points, all fixed. Closing also asks while
  events are held after block in; the debug build's hot reload no longer quits when the close was refused;
  `BlockTime.ini` follows the data folder; scratch copies a day old are cleared; scratch runs make no Claude calls; a
  touchdown without a vertical speed or G stores no landing instead of a 0 fpm one; `VACUUM INTO` file names are UTF-8;
  a pending settle reads `rates.yaml` before loading the flight's lines.

**Working / verified:** debug and release build with no warnings; 972 tests pass in both (814 + 158, one skipped as
before).
qmllint: the same one info line. `--demo --grab` and `--grab --page 3` on the release build left `blocktime.db`
untouched and removed their scratch copies; the debug build made `BlockTime-dev` and showed the same airline.

**Unverified:** in the sim, nothing new to fly for; on your next flight you should see no difference. The close dialog,
the "waiting to settle" notice and the recorder banner were only exercised in tests.

**Next step:** fix step 2, make block in fast (5.1, 5.2, measure 9.1).

## 2026-11-27 — Technical review of 0.16.0

**Done:** the in-depth review from the post-MVP brainstorm (brief `docs/plans/2026-11-27-technical-review.md`),
written up in `docs/reviews/2026-11-27-technical-review.md`. Nothing in the code was changed. Seven area reviews ran
side by side, and every finding was checked against the code before it went in. Committed with the brainstorm's
doc changes (D-214 to D-218, the roadmap's "Next, after the MVP").

**Working / verified:** clean debug and release builds with no warnings; 953 tests pass in both (105 s debug, 26 s
release). qmllint: one info line, an unused import in `qml/ReplayBar.qml:12`.

**Result:** overall grade B−. 1 Critical, 30 Important, 40 Minor.
- Critical: development runs (the debug build, `--demo`, `--grab`) migrate and settle Dave's real `blocktime.db`.
- The most important Important findings:
  - Cancel can discard a flown flight that didn't settle.
  - A disk error mid-settlement could post money twice.
  - A failed read counts as $0 cash, and the lease run then returns airplanes.
  - One `null` field drops a flight's debrief silently.
  - Failed flight-event writes aren't retried.
  - The recorder's warnings are hidden without `--dev`.
  - Closing the window mid-flight discards the flight without asking.
  - The migration runner can't rebuild a table.
  - Block in parses up to 30 log files on the GUI thread.
- Also found: event logs are never deleted. "Kept 30 days" means the readers look at the last 30 files.

**Waiting on Dave:**
- Which steps of the review's suggested fix order to do, and when.
- D-109 against D-214: lock the accepted money, or keep pricing at settlement's rates (finding 4.2).
- Whether the preview's fuel line should be the fuel to add (4.1).
- Prune the event logs, or keep them and fix the "30 days" statements (8.2).

**Next step:** Dave's choice from the review's fix order. Its step 1 (protect what can't be undone) is one session of
small fixes.

## 2026-11-27 — Milestone 15 closed (0.16.0)

**Done:** Dave closed milestone 15 without a further review and asked for the push; `main` is on `origin` (D-121).
Anything he finds goes to a new session. The roadmap to the MVP is complete.

**Unverified:** everything in the entry below is checked on replays only; its "On your next flight you should see"
list still applies.

**Next step:** a new session for the brainstorm on what comes after the MVP (`roadmap.md`, "After the MVP").

## 2026-11-26 — Milestone 15 built: the predictions, the passenger header and `--dev` (version 0.16.0)

**Done (D-192, D-210 to D-213; plan `docs/plans/2026-11-26-milestone-15-predictions.md`):**
- **Dave's call first:** developer mode joined this milestone as a `--dev` flag and milestone 16 was dropped (D-211).
  Milestone 15 is the last milestone to the MVP.
- **Taxi times from Dave's own flights (D-212):** the median of the last 5 completed flights at the airport (taxi out
  from block out to the takeoff roll, taxi in from touchdown to block in), SimBrief's `times.taxi_out` / `taxi_in`
  where there are none. Flights without phase rows (Dave's first three) are skipped. A replay only counts flights
  that blocked in before it.
- **The predictions** (`predictions.h`): the plan's elapsed time and fuel against the distance along the route, from
  the navlog's fixes. They give:
  - the arrival time;
  - the On time reference: block out + taxi out + the plan's enroute time + taxi in;
  - top of climb and top of descent, as distances and times;
  - the landing time;
  - the plan's fuel here and fuel at landing;
  - the plan's cruise IAS.
- **The header** is the arrivals board:
  - `Arrival 12:18 PM` with `On time` / `Early ~9m` (green) / `Delayed ~3m` (red) under it, and in small type under
    KSJC when collapsed;
  - `Arrived 12:01 PM · Gate 4`, `Early 26m` at block in;
  - `… · FL400 · M.80` on the distance line from liftoff to touchdown;
  - a tick on the arc at the plan's top of descent.
- **The in-flight panel:**
  - the climb gains TOP OF CLIMB, TOP OF DESCENT and LANDING;
  - the cruise gains TOP OF DESCENT, LANDING and FUEL AT LANDING (two rows of four);
  - the airspeed bug shows the plan's cruise IAS in cruise, and the fuel gauge gets a bug at the plan's fuel.
- **`--dev`** shows Live's old flight tiles and event feed, and they're hidden without it. It works with `--replay`
  and `--demo`.
- **Code review:** a fresh review found nothing Critical and one Important issue, fixed with a test first. Between
  samples the 1 s tick moved the clock while the distance flown stood still, so the arrival saw-toothed by a second.
  At the 2-minute band's edge, that would have flashed On time / Delayed every second. Airborne, the predictions now
  run on the last sample's time, so a sim freeze holds the estimate. The spec's "or `Early 2m`" (impossible: it reads
  On time) and two code comments that didn't match the code were corrected.

**Working / verified:**
- 953 tests pass in debug and release with no warnings (914 at the start). qmllint reports nothing new.
- Grabs of the KSAN → KSJC replay:
  - in cruise, `128 NM flown · 240 NM to go · FL400 · M.80`, the TOD tick, and `Arrival 12:18 PM` `Early ~9m`;
  - TOP OF DESCENT 135 NM at 11:33 AM;
  - LANDING `11:58 AM` against PLAN 12:07 PM: the real touchdown was at 11:58:59;
  - FUEL AT LANDING 7,183 LB against PLAN 7,040;
  - the bugs at 240 kt and about 9,450 lb;
  - at block in, `Arrived 12:01 PM · Gate 4` `Early 26m`. That flight had no history at either airport, so it used
    SimBrief's 20 + 20 min against the real 9 + 2: the young airline padding its schedule;
  - `--dev` shows the tiles and the feed; without it the page ends at the planned flight panel.
- Release app replaying the climb at 1× (offscreen, software renderer): 0.38% CPU, 46 MB private working set.

**Unverified:**
- The header's line on a real flight on Live (only replays were checked). The first flights out of and into an airport
  read early by SimBrief's padding; it shrinks as the history fills.
- LivePage.qml:78 logs a QML "binding loop" warning for the page's ColumnLayout height in grabs. It's there with the
  old header too (it isn't from this milestone) and nothing visible is wrong.

**Deferred minors (from the review, D-174):**
- The takeoff roll counts as taxi-out time in the estimate (taxi out ends at liftoff there, but at the roll in the
  history), so the estimate runs about 30–45 s late. It's inside the 2-minute band.
- A missing `touchdown` event (if fast sampling never armed) leaves the airborne estimate running through the taxi in
  until block in freezes it. A balked landing after ground contact stays on the ground branch.
- Re-importing a SimBrief plan after liftoff resets the header's route progress for the rest of the flight (the same
  was true before; the predictions make it visible).
- A replay seek now rebuilds the in-flight panel about twice per sample (the header's change and the sample's).
- A plan with navlog times but no fuel values gets no predictions at all, not only no fuel ones.

**On your next flight you should see:**
- At the gate: `Arrival h:mm` under the destination, with no line under it.
- At pushback: `On time` under it. From then on it may drift to `Early ~Nm` (green) or `Delayed ~Nm` (red), and at
  block in it freezes without the `~`. Out of KSJC and into KSAN you already have history, so expect it within a few
  minutes of the truth.
- In the climb: TOP OF CLIMB and TOP OF DESCENT with distances and local times, and LANDING with the plan's time.
- In cruise: TOP OF DESCENT, LANDING and FUEL AT LANDING; an amber bug on the airspeed gauge at the planned IAS and one
  on the fuel gauge at the plan's fuel.
- The header's distance line ends with the altitude and the speed from liftoff to touchdown.
- No tiles or event feed on Live unless you start BlockTime with `--dev`.

**Decisions waiting on Dave:** none (D-211 to D-213 accepted).

**Next step:** Dave reviews 0.16.0 and closes milestone 15 (push `main`, D-121). After that, a new brainstorm on what
comes after the MVP, starting from `roadmap.md` "After the MVP".

## 2026-11-26 — Dave's review of 0.15.1: gauges 200 px, a 0-500 ft radio altitude, the G on LANDING

**Done (D-209, D-210):**
- Gauges 200 px.
- The radio altitude face from 300 ft above the ground, back to the altimeter above 500 ft, on a 0-500 ft dial
  (0-5, `FT × 100`). The `final_approach` marker only arms it now (at 1,000 ft the dial would sit pegged); after a
  go-around it comes back below 300 ft once the airplane has climbed above 500 ft or passed the next marker.
- LANDED's tag: `−562 FPM · 1.41 G`.
- Milestone 15 gains the header's altitude and speed on the distance line (D-210, roadmap and `dashboard.md`):
  feet below the transition altitude, a flight level above it, and indicated airspeed in knots or Mach (Dave settled
  both the same day).

**Working / verified:** the tests pass in debug and release with no warnings. Grabs of the KSJC → KSAN replay show the
radio dial at about 120 ft on short final and `−562 FPM · 1.41 G` after block in.

**On your next flight you should see:** the altimeter until about 300 ft on short final, then the 0-500 ft radio dial
through the flare.

**Milestone 14 closed (0.15.1):** Dave reviewed the app and asked for the push; `main` is on `origin`.

**Next step:** milestone 15 in a new session, from `docs/roadmap.md` and D-210.

## 2026-11-26 — The first flight's fixes (version 0.15.1)

**Done (Dave's answers to the review below, D-205 to D-208):**
- **The approach card** reads "via the KLOMN transition" and "approach, via KLOMN" (`CLEARED RNAV-Z 27 KLOMN`). A
  clearance that names no transition keeps the expected one as its aside, but only for the approach that was
  expected. Named visual approaches keep their name in ATC (`EXP SWEETWATER VISUAL 27`) and in APPROACHES.
- **The gate:** Pre-Flight's DEPARTURE starts with GATE (where to load in) beside ATIS. The in-flight panel shows
  ARR GATE in cruise, the descent, short final and after touchdown.
- **Finish Flight:** the arrival view stays after block in, with the button right of the LANDED placard. The flight is
  still settled at block in; the summary shows after the click. A flight settled at startup shows its summary at once.
- **Gauges** 180 px; each needle glides linearly over the second to the next sample. Live now scrolls in flight.
- A fresh code review found nothing Critical and two Important issues, both fixed with tests first: a clearance for a
  different approach kept the expected one's transition, and any later "via" in an expect call was taken as the
  transition ("via radar vectors"). Two minors were fixed with them: "via the KLOMN" without "transition", and "a" or
  "EXPECT" read as a visual approach's name.

**Working / verified:**
- 914 tests pass in debug and release with no warnings; qmllint reports nothing new.
- Grabs of the KSJC → KSAN replay: GATE 4 on Pre-Flight, `CLEARED RNAV-Z 27 KLOMN` on the approach, and after block in
  the LANDED readouts with ARR GATE 7 and the Finish Flight button.
- Release app: 0.26% CPU during a climb replay with the needles gliding, 69 MB private working set (Task Manager's
  Memory), inside the budget.

**Unverified:**
- The needles' movement by eye (offscreen grabs don't show it).
- Finish Flight on Live after a real block in: the summary should appear only after the click.

**Deferred minors (from the review):**
- At block in the planned flight model settles before the in-flight panel sees block in, so the summary is built and
  thrown away once, unseen, before the arrival view takes over.
- The replay window also waits for Finish Flight at the end of a replay (Claude's call, as Live does); a click shows
  the summary and Replay again.

**On your next flight you should see:**
- GATE with the spot to load in at, at the top of Pre-Flight's DEPARTURE.
- ARR GATE once SayIntentions picks the gate in cruise, through to parking.
- The approach transition on the card: `EXP RNAV-Z 27` with KLOMN beside it, then `CLEARED RNAV-Z 27 KLOMN`.
- The arrival view staying after block in until you click Finish Flight.

**Next step:** Dave reviews 0.15.1, then closes milestone 14 (push `main`). Then milestone 15 in a new session.

## 2026-11-26 — First flight on 0.15.0 (KSJC → KSAN): review of the event log

**Done:**
- Reviewed Dave's test flight (`events-2026-11-27.jsonl`, flight 8, KSJC Gate 4 → KSAN Gate 7, block 1:12, score 86)
  against his notes. Nothing is lost or mis-settled: block out/in, the phases, the markers, the arrival gate, the
  debrief and the money all match the log.

**Broken (found from the log, not fixed yet):**
- **The approach's transition never shows.** "Expect the RNAV-Z runway 27 approach via **the** KLOMN transition" (the
  "the" defeats `via (\w+) transition`), then "Cleared for the RNAV-Z runway 27 approach, **via KLOMN**" (no word
  "transition"), and the cleared call also wipes the expected call's aside. The card showed `CLEARED RNAV-Z 27`.
- **Named visual approaches aren't read**, in ATC ("Expect the Sweetwater Visual runway 27 approach") or in the ATIS
  ("SWEETWATER VISUAL RWY 27 APCH IN USE"): the APPROACHES readout stayed empty on the arrival.
- **The load-in gate was off screen.** "Load in at KSJC, …, Gate 4" is still in the planned flight panel, but that
  panel now sits under the header and the Pre-Flight panel, below the fold. D-184 had taken the gate out of the header.
- **The expected arrival gate isn't shown before taxi in** (D-184 moved it to the status line's `Taxiing to …`).
  SayIntentions picked Terminal 1 Gate 7 at 01:37Z, in cruise.

**Working as designed, but noted:**
- `Arriving ~6:41 PM` all flight: block out plus SimBrief's est_block (1:44, with its default 20 min taxi out and 20 min
  taxi in; the real ones were 11 and 2). On time / early / late is milestone 15, not built yet.
- The gauges update once a second (the recorder's 1 Hz samples) with a 400 ms glide (D-179).
- Landing lights came on 70 s after 10,000 ft: the lamp flashed for 10 s and the debrief took 6 points.
- A 55 s sim freeze at the top of descent (`sim_unresponsive`): the descent phase was logged late with its true time.

**Decisions for Dave (asked in the reply):** gauge size, gauge update rate, the gate cards, and a Finish Flight button
that keeps the arrival view up after block in.

**Next step:** Dave's answers, then the fixes as 0.15.1 before milestone 15.

## 2026-11-26 — Milestone 14 closed (0.15.0)

**Done:**
- Dave approved D-204 (now Accepted), including the first-fix lamps that change D-195's table, and closed the
  milestone. A fresh release build is in `buildd-release` for his next flight. `main` pushed to `origin` (D-121).

**Unverified:**
- The items in the entry below: the flips, the wave and the flashing by eye; the cockpit lines reaching the app on a
  real flight; the panel's fit on Live; SayIntentions' wording beyond the fixtures.

**On your next flight you should see:**
- The in-flight panel from block out: the beacon lamp and the ground speed gauge for the push.
- The clearance and each ATC instruction on the ATC card within about 30 s, with LATEST on what the last call changed.
- DEST ATIS from 200 nm out, then the arrival ATIS readouts in the descent.
- Lamps flashing only while a switch is wrong by the debrief's rules, and stopping once fixed.
- The radio altitude face below 2,000 ft on approach.

**Next step:**
- Milestone 15, the predictions and the passenger header (`roadmap.md`), in a new session (D-121), starting from this
  entry.

## 2026-11-26 — Milestone 14 built: the in-flight panel (version 0.15.0)

**Done:**
- Dave approved mockup v2 (`docs/images/dashboard-inflight-v2.html`) with his additions (D-203):
  - souls on board and fuel remaining in every phase, fuel remaining at the plan's endurance rate;
  - the pounds on the fuel gauge;
  - a radio altitude face below 2,000 ft AGL;
  - the three-hand altimeter (D-202);
  - ICAO spellings for the ATIS words (`JULIETT`).
- Built to it, tests first, one commit per task:
  - **D-200:** ATC every 30 s, the destination ATIS from 200 nm, and debrief check 2 ending at the transition
    altitude for new flights. Stored flights keep their measurement, pinned by a test.
  - **Pre-Flight:** hides at block out, shows the ATIS as its word, and no longer shows the departure frequency or
    the taxi route.
  - **One shared reading of the cockpit** for the debrief and the lamps. Cockpit lines now reach the app and replays.
  - **The lamps** (`LampBoard`), with the debrief's windows.
  - **The ATC card:** ATC's words to slot changes (`readInstructions`) and the card itself (`AtcCard`), with LATEST
    and repeat-proof rebuilds.
  - **The readouts by phase:** the arrival ATIS, SOULS and FUEL REMAINING, the radio altitude switch
    (`AltitudeFace`), and the landing's stars from the debrief.
  - **`InFlightModel`** and **`qml/InFlightPanel.qml`**: lamps, four steam gauges, the ATC card across the panel, the
    readouts four a row, and flips in a wave.
- A fresh code review found nothing Critical and three Important issues, all fixed with tests:
  - a seek in an open replay window ran a flip wave;
  - a flight retried after a sim crash kept the first attempt's lamp windows;
  - KLAS's "cross-runway 1R, then continue taxi via …" was read as a taxi instruction for runway 1R.
- I re-graded one of its minors as Important and fixed it: the beacon, APU, climb STD and taxi-in strobe lamps now
  stop at the first fix, as the debrief measures. This changes D-195's approved table (below).
- The remaining minors are deferred (below).

**Working / verified:**
- 907 tests pass in debug and release with no warnings (792 at the start). qmllint reports nothing new.
- Grabs of the KSAN → KSJC replay with the header collapsed, at block out, taxi out, the climb, cruise, the descent,
  the approach call, short final and taxi in, match the mockup. Built still: `docs/images/dashboard-inflight-built.png`.
- On that leg the lamps would flash only for GEAR DN on short final, which is the 0.11.0 gear bug the debrief also
  scored (`LampBoard.KsanKsjcFixture`).
- The arrival view, the tallest, ends near 755 px on Live with the header collapsed (measured from the replay grabs,
  minus the replay bar).

**Unverified or broken:**
- **The flips, the wave and the flashing**: offscreen grabs don't show animation. Dave checks them by eye.
- **Live in a real flight**: the cockpit lines reaching the app from the recorder (blocktime-sim has no unit test),
  and the panel's fit on Live (estimated, not grabbed).
- **SayIntentions' wording** beyond the two fixtures. A phrase BlockTime can't read leaves its slot as it was.
- **Replays of older logs show ATC up to a minute late.** Logs before this version fetched ATC every 60 s, and their
  clearance reached the log only at block out.
- **Deferred minors from the review** (D-174: fix if they get in the way):
  - The card's rebuild is O(N²) with uncached regexes: a seek costs about 1.5 s in debug.
  - Unread phrasings leave slots stale: a bare "maintain 5300", named visual approaches ("Sweetwater Visual
    runway 27"), and "proceed direct to X" (shown as "DIRECT TO"). "Alpha-4" shows as "A-4".
  - A SimBrief re-import that changes only the SID drops the card's messages until block out re-logs them.
  - Check 2's new label shows on old flights that were measured to 10,000 ft.
  - On Live opened mid-flight, the first sample glides the altimeter hands and the first ATC fetch flips a wave.
  - After a crash and retry, the card keeps the crashed attempt's climb clearances.

**What Dave should see (no sim needed):**
1. Flights → KSAN → KSJC → Replay, header collapsed (click the pill). At block out the Pre-Flight panel goes and the
   in-flight panel appears:
   - the lamps (beacon and seat belts lit);
   - GROUND SPEED and RADIO ALTITUDE faces;
   - DEPARTURE readouts with SOULS 49 (44 PAX + 5 CREW) and FUEL REMAINING about 2:47.
2. Taxi out: ATC reads ALTITUDE `CLIMB VIA SID` (EXP FL400 +10 MIN), ROUTE `PADRZ2 IKAYE`, and TAXI
   `A, A7, B, B1` (RWY 27) on the right with its placard lit amber. Squawk 3166.
3. Play at 10×:
   - At liftoff the speed gauge flips to AIRSPEED.
   - Above 3,000 ft above the ground the altitude gauge flips to the three hands.
   - Watch the ALTITUDE card flip at each climb clearance.
4. Cruise: ALT STD lit, the altimeter's short hand on 4, CRUISE FL400.
5. Descent:
   - The cards change in a wave: ARRIVAL readouts with ATIS `JULIETT`, `ILS 30L · RNAV-Z 30R`, ALTIMETER 30.19 SET
     AT TL, STAR `SILCN6 TROXX`.
   - ATC shows DESCEND VIA SILCN6, then EXP ILS 30L (KLIDE).
6. The approach call: HEADING 320 LEFT, 2,700 UNTIL ESTABLISHED and CLEARED ILS 30L, all three lit LATEST, flipping in
   a wave left to right.
7. Short final:
   - the radio altitude face again;
   - VREF 129 FLAPS 40, with the bug on the airspeed;
   - GEAR DN flashing (that log's gear bug).
8. After touchdown: LANDING ★★★★★ −100 FPM and GATE 4. Then TAXI `K` to TERMINAL A GATE 4, and HOLD SHORT
   `CROSS 30R`.
9. Seek with the replay bar: nothing flips on the jump.

**On your next flight you should see:**
- The panel from block out, with the beacon lamp and the ground speed gauge for the push.
- A clearance on the ATC card within 30 s of ATC saying it; the card's slots change only when ATC changes them.
- DEST ATIS in cruise from 200 nm out, then the arrival ATIS readouts in the descent.
- A lamp flashing only while a switch is wrong by the debrief's rules, stopping as soon as you fix it. Starting the
  APU on taxi in, or strobes on to cross a runway, don't flash.
- The radio altitude face below 2,000 ft on approach, and the three hands after a go-around until the next short
  final.

**Decisions for Dave:**
- D-204 (Proposed), Claude's calls while building. The ones that change what you approved:
  - **The first-fix lamps:** the beacon, the strobes after taxi in, the APU after the transition altitude and STD in
    the climb stop at the first fix, as the debrief measures them. As D-195's table was written, they would have
    flashed for an APU started on taxi in or strobes back on to cross a runway.
  - **Sizes:** gauges 128 px and readout windows 30 px (the Pre-Flight panel's too), so the arrival view fits 760 px.
  - **The ATC card:** touchdown clears TAXI and HOLD SHORT, so the taxi in starts empty.
  - **The ATC card:** "continue taxi via" keeps the runway or gate it leads to.
- The rest of D-204 is implementation detail (the replay's cockpit lines, the retry reset, the shared runway tag).

**Next step:**
- Dave tries the replay (the steps above), confirms D-204, and closes milestone 14: push `main` (D-121). Then
  milestone 15, the predictions and the passenger header, in a new session.

## 2026-11-26 — Milestone 14 planned: the in-flight panel (docs only)

**Done:**
- Plan `docs/plans/2026-11-26-milestone-14-inflight-panel.md`, eleven tasks:
  1. the v2 mockup first;
  2. D-200 (ATC every 30 s, the destination ATIS from 200 nm, check 2 to the transition altitude);
  3. the Pre-Flight changes (hides at block out, the ATIS word, no departure frequency);
  4. one shared cockpit reading, with `cockpit` lines reaching the bridge and replays;
  5. `LampBoard`;
  6. the ATC phrase readers;
  7. `AtcCard`;
  8. the phase readouts and the arrival ATIS;
  9. `InFlightModel`;
  10. the QML panel;
  11. close.
- Found while planning: `cockpit` lines only go to the log today. The recorder doesn't pass them to the app, and the
  replay skips them, so the lamps need Task 4 first.
- Claude's calls in D-201. Dave confirmed them all, with one change: the ATIS words in ICAO's spelling (`JULIETT`).
  He's fine with no lamp windows after block in, since the Flight Summary shows from there.
- Dave reworked the altitude gauge (D-202): three hands on a 0–9 dial, read like a clock. A short hand for the ten
  thousands, a long one for the thousands and a skinny one for the hundreds; no drum.

- Task 1 done: Dave approved mockup v2 (`docs/images/dashboard-inflight-v2.html`) with his additions: souls on
  board and fuel remaining in every phase, the pounds on the fuel gauge, and a radio altitude face (D-203).

**Next step:**
- Milestone 14, Tasks 2 to 11 (being built in the same session).

## 2026-11-26 — The in-flight brainstorm: milestones 14–16 designed (docs only)

**Done:**
- Brainstorm with Dave from the mockup `docs/images/dashboard-inflight-v1.html` (ten moments of KSAN → KSJC with ATC's
  real words). Written up in `docs/dashboard.md`, "The in-flight panel", and D-191 to D-199. CLAUDE.md notes the one
  animation exception (D-195). `roadmap.md` has milestones 14, 15 and 16.
- Dave's calls: no radio frequencies anywhere, including the Pre-Flight departure frequency (D-191); the header as the
  passenger and family view, `Arrival 12:35 PM` with On time / Early / Delayed under it, measured from block out
  (D-192); the ATIS letter as its word and the arrival ATIS readouts (D-193); the panel from block out (D-194); lamps
  flashing while wrong, seat belts on to at least the transition altitude (D-195); the 0–40 kt ground speed gauge;
  the ATC card with ATC's approach transition (D-197); flips per card in a left-to-right wave (D-198); developer mode
  last.

- A builder check (a fresh reviewer reading the spec) raised three questions; Dave answered them (D-200): ATC fetched
  every 30 s from block out (was 60 s), the destination ATIS from the `within_200nm` marker (was top of descent), and
  debrief check 2 ending at the transition altitude for new flights (was 10,000 ft).

**Decisions for Dave:**
- Claude's calls, Proposed: the 2-minute On time band and the "time from here" prediction (D-192); the lamp windows
  per check (D-195); the 60 ms wave step (D-198); the three-milestone split (D-199).

**Next step:**
- In a new session (D-121): plan milestone 14 from `roadmap.md` and `dashboard.md`, "The in-flight panel", starting
  with the v2 mockup.

## 2026-11-26 — Milestone 13 closed (0.14.0)

**Done:**
- Dave looked at the build and closed the milestone. `main` pushed to `origin` (D-121).

**Unverified:**
- The items in the entry below: the collapse click, the gate polling on a real flight, and SayIntentions' wording
  beyond the fixtures. Dave confirmed D-188 and D-190 (now Accepted).

**Next step:**
- In a new session (D-121): the brainstorm for the in-flight panels, the predictions (TOD, the block-in estimate) and
  the frequencies (`roadmap.md`, "Then"), starting from `docs/dashboard.md` and D-179.

## 2026-11-26 — Milestone 13 built: the Pre-Flight panel and the collapsing header (version 0.14.0)

**Done:**
- Dave approved the mockup (`docs/images/dashboard-preflight-v1.html`), then the plan's tasks 2–9 were built tests
  first, one commit each:
  - ATC's words through D-168's plain form; the clearance (SID, initial altitude, squawk, departure frequency,
    expected runway) and the taxi route read from them; the 30-minute countdown;
  - wind, temperature, precipitation and the altimeter from the ATIS and its METAR;
  - the plan's SID and transition, ZFW, cargo and takeoff runways from the stored OFP (no migration), and the load
    sheet with cargo split into the holds;
  - `PreFlightLog`: only the origin's messages since planning, block in starts over; SimBrief's runway and SID until
    ATC changes them (D-189);
  - SayIntentions polled at the gate (a flight planned, the sim connected), so the clearance shows before pushback;
    the ATIS every 5 minutes;
  - `PreFlightModel` and `qml/PreFlightPanel.qml` (with `InstrumentPanel` and `Readout`, ready for the in-flight
    panels), on Live and in the replay window;
  - the header collapses to the pill bar with a click, remembered in `%LOCALAPPDATA%\BlockTime\BlockTime.ini`.
- The 737-800 BCF's holds in `config/catalog.yaml` come from Dave's `simbrief.ps1`.
- Smaller calls in D-190 (Proposed).
- A fresh code review found nothing Critical and two Important issues, both fixed with tests:
  - after a turnaround the gate never re-logged the new origin's ATIS (the last leg's destination, often the same
    letter since the descent); the same applied to the clearance after an interrupt;
  - a plan of 30R with an ATIS of "30L,30R" was flagged as changed to 30L.
- Its five Minor findings are deferred (below).

**Working / verified:**
- 792 tests pass in debug and release with no warnings (741 at the start). qmllint reports nothing new.
- Grabs of Dave's KSAN → KSJC replay, expanded and collapsed:
  - taxi out: the whole panel with the real values (13,439 lb, ZFW 112,967 lb, 44 passengers, cargo 2,420 lb as
    1,075 forward and 1,345 aft, FL400 / 18,000, runway 27 at 275°, Dry, Calm, 19 °C, 30.09 inHg, ATIS L,
    `PADRZ2 IKAYE` cleared, squawk 3166, 119.6, taxi `A, A7, B, B1`);
  - cruise: the panel gone and the header collapsed to one row.
  - Built still: `docs/images/dashboard-preflight-built.png`.
- Collapsed, the panel fits above the fold in a 760 px window.

**Unverified or broken:**
- **The click that collapses and expands the header**, and the ini being written: there is no input in an offscreen
  grab. Reading the ini is verified.
- **Polling at the gate on a real flight**: the clearance should appear within a minute of the readback, before
  pushback. Dave's older logs carry the clearance only from block out, so their replays show it from there.
- **SayIntentions' wording** beyond the two fixtures, for example "climb and maintain", "radar vectors" or a foreign
  ATIS. Missing pieces show a dash; fix from the log.
- **Deferred minors from the review** (D-174: fix if they get in the way):
  - after a settlement failure, or a restart mid-flight, the panel and the gate polling come back for the flight
    just flown;
  - with no SimBrief plan, a cleared SID is tagged CHANGED;
  - a clearance with no `stamp_zulu` is dropped;
  - the screw slot in `InstrumentPanel.qml` uses three literal sizes instead of Theme tokens;
  - one `runwayTag` branch can't be reached.
- `%LOCALAPPDATA%\BlockTime\catalog.yaml` still has the BCF estimates. Copy the repo's three hold lines there if
  wanted (no BCF is leased).

**What Dave should see (no sim needed):**
1. Open BlockTime with a flight planned. The Pre-Flight panel is under the header: passengers right away, then block
   fuel, ZFW, cargo by hold, FL and transition altitude once the SimBrief plan is imported. The runway and SID show
   SimBrief's, tagged PLAN.
2. Click the pill: the header shrinks to `KSAN ( pill ) KSJC`, the marker and one line. Click again to expand it.
   Restart BlockTime: it opens the way you left it.
3. Flights → KSAN → KSJC → Replay. At the gate the panel shows the plan. From block out it shows the clearance with
   squawk 3166, then the taxi route. At liftoff it's gone.

**On your next flight you should see:**
- With the sim connected at the gate, the ATIS letter, wind, OAT and altimeter within a minute.
- After the clearance readback, within a minute: the squawk, the departure frequency, `Climb via SID` and the
  countdown (amber, red in the last 5 minutes).
- If ATC changes the runway or the SID, the amber `PLAN …` flag.
- After pushback, the countdown gone and the taxi route showing.
- At liftoff, the panel gone.

**Decisions for Dave:**
- D-188 (Proposed), Claude's design calls:
  - polling SayIntentions at the gate;
  - the panel shows until liftoff;
  - the runway order (ATC, then the ATIS, then the plan) and the heading from the plan's takeoff report;
  - wind from the spoken ATIS;
  - the plan's extras read from the stored OFP;
  - the collapse remembered in an ini file.
- D-190 (Proposed), smaller calls while building:
  - tags on the readouts;
  - the glow as a text outline;
  - an instant collapse;
  - cruise and transition altitude as two readouts;
  - no hold split when SimBrief's cargo exceeds the holds.

**Next step:**
- Dave tries it (the steps above, then a real flight), confirms D-188 and D-190, and closes milestone 13: push `main`
  (D-121). Then the brainstorm for the in-flight panels, the predictions and the frequencies (`roadmap.md`, "Then").

## 2026-11-26 — Milestone 13 planned: the Pre-Flight panel and the collapsing header (docs only)

**Done:**
- Plan `docs/plans/2026-11-26-milestone-13-preflight-panel.md`, ten tasks: the mockup first, then the ATC plain form
  (D-168), clearance and taxi parsing, the ATIS/METAR readers, the plan's extras and the load sheet, `PreFlightLog`,
  polling SayIntentions at the gate, `PreFlightModel`, the panel in QML, the header collapse, then close.
- Dave's answers (D-187): the header collapses with a click in the pill bar, keeping the marker and its label; no
  frequency readout yet (moved to the in-flight brainstorm); the FMC line has only the cruise level and transition
  altitude; mockup first.
- Claude's calls in D-188 (Proposed), the main ones:
  - poll ATC and the origin's ATIS from planning, not block out; the clearance came 3 minutes before block out on
    KSAN → KSJC, so today it only reaches the log after the push;
  - the panel shows until liftoff, for the taxi route;
  - the runway is ATC's, then the ATIS's, then the plan's, with the heading from the plan's TLR;
  - the collapse is remembered in an ini file.
- Found: Dave's stored OFPs have `general.sid_ident` / `sid_trans` (`PADRZ2` / `IKAYE`) and a takeoff report with
  each runway's magnetic course, so the full SID and the heading need no guessing. Dave's `simbrief.ps1` confirms the
  4:5 belly split already in the catalog, and gives the BCF's hold figures.

**Next step:**
- Dave reviews the plan and D-188. Then milestone 13 starts with Task 1, the mockup, in a new session (D-121) or this
  one.

## 2026-11-26 — Questions answered: network use, MCP, ATC comms, frequencies (docs only)

**Done:**
- Dave asked about using BlockTime from other PCs, a shared database (PostgreSQL, then Dropbox), an MCP server, ATC
  comms on Live and replays, and SayIntentions' frequencies. Outcome: BlockTime stays on the sim PC only, and an MCP
  server inside the app goes on the roadmap towards the end (D-186, `roadmap.md`).
- `notes/sayintentions-api.md` has a new Frequencies section: no documented endpoint gives "now" and "next";
  `getWX` with `with_comms=1` has the published ones, `getAirSpaceFrequencies` the handoff ladder, and
  `getCurrentFrequencies` has an undocumented answer. `dashboard.md`'s open item points there.

**Unverified:**
- `getCurrentFrequencies`: call it once in each phase on a real flight and save the answer, before the frequency
  readouts are designed.

**Next step:**
- Unchanged: milestone 13, the Pre-Flight panel, in a new session (D-121).

## 2026-11-26 — Milestone 12 closed (0.13.0)

**Done:**
- Dave tried the reworked header on replays and approved it. He confirmed every proposed decision: D-160, D-161,
  D-162 (milestone 10), D-183 and D-185 are now Accepted.
- `main` pushed to `origin` (D-121).

**Unverified:**
- On Dave's next real flight he should see the header through a whole flight: `Departing soon` until liftoff, the
  marker sliding through the sub-phases, Arrival turning green at touchdown, then at block in `Arrived … · Gate …`
  with the summary below and the arc still coloured. The real app's settle → summary cycle hasn't run end to end.

**Next step:**
- Milestone 13, the Pre-Flight panel (`docs/roadmap.md`, D-153), in a new session (D-121), starting from this
  entry. For later: the pill and status lines may leave the header on a summary (`docs/dashboard.md`, "Open before
  building").

## 2026-11-26 — Milestone 12: the header reworked with Dave (D-184, D-185)

**Done:**
- Three rounds of mockups with Dave (`docs/images/dashboard-header-v2.html`, steps through a flight with Next), then
  built into the app: one top line (airline centred, `XLY 8` and the clock level with it), a flat arc between the
  airplanes with no text above the marker, `Flight 8` and the cities under the arc, `Departing soon` / `Departed
  10:43 AM` and `Arriving ~12:24 PM` / `Arrived 12:24 PM · Gate 4` under the airports, the pill green / cyan with a
  raised red marker sliding through sub-phases, and status lines that roll on a change. About 130 px shorter.
- Arrival now starts at touchdown (Landing and Taxi in moved from Descent), in `FlightStages` and the pill.
- `pillMarker()` replaces the pill's divisions (`phase_pill.h`); `FlightStages::boardingStarted()` moves Pre-Flight
  from Preparing to Boarding; RecorderBridge has `pillMarker` and `blockInTime()`.
- The header's block in time is now the event's (the brake set), so the final clock matches the summary's block time.
- US spelling on screen: Refueling, centerline (stored names unchanged).
- Noted for later: the pill and status lines may leave the header on a summary (`docs/dashboard.md`).

**Working / verified:**
- 741 tests pass in debug and release, no warnings, qmllint clean apart from ReplayBar's old unused-import Info.
- Grabs of Dave's KSAN → KSJC replay at taxi out, cruise, approach, landing and block in, and `--demo`, match the
  mockup (`docs/images/dashboard-header-v2-*.png`).
- The status lines' push / in-place / rebuild logic checked in a throwaway QML harness.
- A fresh code review found nothing Important; its minors that show on screen were fixed (a seek no longer
  animates, the pill's colour fade works, no marker slide on resize), with two more tests (741 in all).
  Left as notes: a touchdown logged before the landing phase puts the Landed stage line in Arrival a moment early
  (nothing shows stage lines now); on a summary shown at app start the pill reads Pre-Flight (the "for later" idea).

**Unverified or broken:**
- The roll and slide animations weren't seen in the app (grabs are stills and the replay opens paused). Dave: replay
  a flight at 10× and watch the status lines roll and the marker slide.
- The real app's settle → summary cycle with the new destination line (a test covers it).
- D-185 (Claude's smaller calls) and D-183 wait on Dave.

**Next step:**
- Dave tries the header (replay at 10×, `--demo`), then closes milestone 12: push `main` (D-121).

## 2026-11-25 — Milestone 12 built: the dashboard header (version 0.13.0)

**Done:**
- **Planning with Dave** (on his laptop, no sim): his idea for the panels below the header, an inset instrument
  panel with steam gauges and glass indicator lamps, was mocked up, approved and recorded for later (D-179,
  `docs/dashboard.md`, mockup in `docs/images/`). Then milestone 12's design: the feed stays beside the tiles until
  developer mode (D-180, Dave), airports get a city (D-181), and route progress, the pill's divisions and every
  status line's wording (D-182). A builder check's findings were folded into the spec before Dave approved it.
- **Plan** `docs/plans/2026-11-25-milestone-12-dashboard-header.md`, ten tasks, executed inline, tests first:
  - migration 9: `airport.city`, filled by `blocktime-import` from OurAirports' municipality;
  - the stored OFP's navlog as the route (stored plans have `navlog` as an array, `notes/simbrief-api.md`), with a
    cut-down copy of Dave's KSAN → KSJC plan as a fixture;
  - `RouteProgress` (forward-searching projection, never backwards) and `AltitudeArc`;
  - one shared flight-level rule (`header_text.h`), the pill's sections, Pre-Departure renamed Pre-Flight;
  - `StatusLines`, fed with everything `FlightStages` gets, plus the shutdown checklist;
  - `RecorderBridge.statusLines/checklist/pill`, a `DashboardHeader` object, `qml/FlightHeader.qml` on Live and in
    the replay window. The stages column (`FlightProgress.qml`) is gone; the feed stays.
  - The replay now plays the `arrived` phase logged in the same instant as block in, so its pill reaches Arrival.
- Smaller calls in **D-183 (Proposed)**.

**Working / verified:**
- 736 tests pass in the debug and release builds, with no warnings; qmllint reports nothing new (one Info in
  `ReplayBar.qml` is from milestone 11).
- Grabs on a scratch copy of Dave's data (after running the import on it): `--demo` in cruise, and Dave's KSAN →
  KSJC leg replayed at the gate, taxi out, climb, cruise, approach and block in. Cities, block clock, the arc
  coloured red → green → blue by altitude, distances adding up to the route, the pill and the status lines all read
  as designed; at block in every stage is green, Arrival is current and the checklist shows.
- Code review (fresh reviewer): two Important findings fixed with tests. On a real flight, settling wiped the
  summary's arc and "Off … · rwy" line (the model reloads with no flight before the summary); a summary shown at
  startup read as a flight not yet flown.

**Unverified or deferred:**
- The real app's settle → summary → At Gate Turnaround / Done for now cycle on a real flight (covered by a test with
  the model's order, not run end to end).
- Known minor issues (D-174, fix if they get in the way): the marker can run ahead when vectors cut a corner within
  three legs of a route that doubles back; the arc repaints on every header change, including once a second at the
  gate; without a plan the marker says FL350 while the cruise line says 35,000 ft.
- How the header fits on Dave's screen at the gate: it pushes the planned flight and tiles down, so Live scrolls.

**What Dave should see (no sim needed):**
1. Update, then run `blocktime-import` once (README, "After updating to 0.13.0"): it fills in the airports' cities.
2. Open BlockTime: with a flight planned, Live opens with the header: `XLY 1231`, your airline, `San Diego to Las
   Vegas` (your cities), `Plan 1:05` and `Block in ~…`, the dotted arc, Pre-Flight in progress and "Preparing
   aircraft for flight".
3. Flights → a recent flight → **Replay**, at 10×: the GSX line, then Pushback and startup, Taxiing to runway …, the
   arc filling in colour behind the marker with its altitude and speed, Climbing to FL…, Cruising, Descending into …,
   Final approach, Landed, Taxiing to …, Parked at … with the checklist.
4. `BlockTime.exe --demo` shows the header in cruise on a made-up Seattle → San Diego flight.

**On your next flight you should see:** the same header live, the block clock running from block out, and at block in
the header staying put with the summary below it (arc still coloured, "Off … · rwy" kept).

**Decisions for Dave:**
- **D-183 (Proposed):** the calls made while building. The two you'll notice: a step climb's line starts as "Leaving
  FL370" (the recorder doesn't say which way yet) instead of "Step climb", and gate names read as they are
  ("Taxiing to Gate C11", not "Taxiing to gate Gate C11").

**Next step:**
- Dave tries the steps above and closes milestone 12; then milestone 13, the Pre-Flight panel in the instrument
  panel look (D-153, D-179), in a new session.

## 2026-11-25 — Milestone 11 closed: flight replay

**Done:**
- Dave tried replays of his own flights and closed milestone 11 (2026-11-25). Two fixes came from his tries: a replay
  starts after the previous leg's block in (D-177) and 15 s before the flight's first event (D-178).

**Working / verified:**
- 686 tests pass in the debug and release builds, with no warnings. Grabs of the KLAS → KSAN replay open at the gate in
  Pre-Departure with nothing from the previous leg.

**Unverified or broken:**
- The known minor issues in the entry below stay open (D-174: fixed if they get in the way).
- D-176 (the smaller calls made while building) accepted by Dave.

**Next step:**
- Milestone 12, the dashboard header and status lines (`docs/dashboard.md`, D-151, D-152, D-154), in a new session
  (D-121): write its plan first, and settle the Proposed calls in D-151 (the line under the identity row, the arc's
  marker by distance flown, equal-width pill sections). Check each panel with `--replay … --at … --grab`.

## 2026-11-25 — Milestone 11 built: flight replay as its own process (version 0.12.0)

**Done:**
- **Gut check with Dave before starting:** replay is the right feature (since D-174 it's how dashboard work gets
  checked), but D-165's in-app design spent most of its cost on sharing a window with the real recorder. Dave chose a
  separate, read-only process (D-175); `docs/replay.md` rewritten, the roadmap updated.
- **Plan** `docs/plans/2026-11-25-milestone-11-replay.md`, ten tasks, executed inline (D-033), tests first:
  - core: the telemetry line and block events read back from JSON (`telemetry_json.h`, the recorder's `toJson` moved
    there); the feed's lines (`feed_text.h`, shared with the recorder); the replayer (`flight_replay.h`: the day files
    from the day before block out, which lines replay as what, offsets with the sim's pauses taken out, seeking, a
    speed/pause clock); `Database::openReadOnly`, `flownFlightView`, `latestFlightId`;
  - app: Live reads the time from its bridge (D-166: block clock, feed times, Ready time); `PlannedFlightDisplay`, a
    base for `PlannedFlightModel` and the replay's read-only `ReplayPlannedFlight`; `ReplaySession`;
    `BlockTime.exe --replay <id | last> [--speed] [--at] [--grab]` with `ReplayWindow.qml` and `ReplayBar.qml`; a
    Replay button on every Flight Summary (Flights, and Live after block in), greyed once the log is gone.
  - a full-format fixture, `tests/data/flight-ksan-ksjc/` (Dave's leg of today, PA messages and audio links removed).
- Smaller calls in **D-176 (Proposed)**.

**Working / verified:**
- 681 tests pass in the debug and release builds, with no warnings; qmllint reports nothing.
- `--replay last --at cruise --grab` and `--at block_in` on Dave's real KSAN → KSJC leg: the day's times in the feed,
  the stages, M.80 at FL400, the planned panel with only Copy route; at block in the summary with Replay again and no
  turnaround buttons. `blocktime.db`'s hash was unchanged after the replay.
- `--demo --page 1 --grab` (scratch data copy) shows the Replay button on Flights.
- Code review (fresh reviewer): one Important finding fixed. A pause with no `unpaused` after a reconnect in the
  lead-in would have collapsed the whole flight into one instant; a session boundary now ends the pause
  (`FlightReplay.SessionBoundaryEndsAPause`).

**Unverified:**
- Watching a replay play in a real window at each speed, Pause, Replay again and Close (the grabs hold the replay;
  a test covers the timer).
- The Replay button launching the second window from the main app (`QProcess::startDetached`).

**Fixed after Dave's first try (D-177):** the KLAS → KSAN replay opened on the previous leg's final approach and
showed its deboarding under Pre-Departure; it now starts at the gate after that leg's block in. `--grab` without `--at`
now shows the replay's opening instead of an empty Live. Then, at Dave's suggestion (D-178), a replay starts 15 s
before the flight's first event (on KLAS → KSAN, the GSX refuelling request at 23:42:36), skipping the quiet minutes at
the gate.

**Known minor issues from the code review (left for now, D-174):**
- A lead-in that starts mid-pause plays the paused part (up to 30 min of a frozen gate; 3 min at 10×), unless an event
  comes after the pause ends (D-178 then starts 15 s before it).
- A sim disconnect in the lead-in isn't replayed as `sim_stopped`, so GSX services Live dropped that day keep showing.
- `--replay last` with no settled flight, or a mistyped id, says "The log for  is no longer on this PC".
- `--at H:MM` counts time after block out without the pauses, so after a pause it lands later than the block clock
  says.
- The Replay button doesn't pass the main app's `--log-dir` on.

**What Dave should see next time he looks (no sim needed):**
1. Flights → pick a flight from the last 30 days → **Replay**: a second window opens on that flight's lead-in, pill
   `Replay`, the bar at 1×.
2. Press **10×**: the stages, tiles and feed move ten times faster, with that day's times.
3. **Pause** stops it; **Resume** carries on.
4. At block in: the summary, `■ REPLAY ENDED`, **Replay again** starts over from the lead-in; **Close** closes the
   window. The main window kept recording throughout.
5. A flight older than 30 days: Replay greyed with "The log for … is no longer on this PC".

**Next step:**
- Dave tries the steps above; then milestone 12 (the dashboard header and status lines) in a new session, checked
  with `--replay … --at … --grab`.

## 2026-11-25 — Milestone 10 closed: the MVP is done

**Done:**
- Dave closed milestone 10 (2026-11-25): no more sim tests for it; anything odd gets fixed as it comes up in normal
  flying. **The MVP is complete** (`docs/roadmap.md`).
- Version 0.11.1 on `main`, pushed: the debrief with fourteen checks (including the two APU checks, D-172, D-173),
  landing stars, the score and averages, and Claude's review following Dave's corrections (D-171). 646 tests pass.

**Never exercised in the sim (fix if they come up):**
- the APU lines on a real flight (777 `APURunning`, the 737's 300 °C EGT) and the two APU checks;
- a real bounce counted by the `bounces` event;
- Retry after a failed review (network off; Dave: an edge case);
- the 777's VREF and landing flaps in flight;
- leg 1 of the sim test (2026-11-25) keeps its stored gear-up miss and old review (Dave: leave as is).

**Next step:**
- Milestone 11 (flight replay, D-163..D-168) in a new Claude Code session (D-121), starting from this entry.

## 2026-11-25 — Two APU checks (version 0.11.1)

**Done:**
- Dave asked for two APU checks (D-172): **APU off by the transition altitude** (−6 when missed) and **APU on at the
  gate** (−2): the selector on when the last engine stops at block in, since he may switch it on only once parked
  (D-173). Built with tests first:
  - the `cockpit` event gains `apu_switch` and `apu_running` from PMDG's data (777 `APURunning`; 737 the selector on
    and EGT ≥ 300 °C: a running 737 APU sits at 390–470 °C, so 400 °C flickered on the fixture);
  - two measured parts, migration 8 for their lookup rows, two checks in the scoring, APU lines in Claude's timeline;
  - flights measured before 0.11.1 show the two checks as "Not measured on this flight";
  - the fixture now carries the APU (off at 23:58 before takeoff, running at block in): still 62.
- 645 tests pass; release and debug build clean; qmllint reports nothing.

**Unverified:**
- In the sim: the APU lines on both families (the 777's `APURunning`, the 737's 300 °C), and the two checks on a real
  flight. Check on the next flight: the debrief lists "APU off by the transition altitude" and "APU on at the
  gate".

**Next step:**
- Milestone 11 (flight replay, D-163..D-168) in a new session.

## 2026-11-25 — Milestone 10 sim test: one BBJ2 leg, KSAN → KSJC; the 777 checks at the gate

**Done:**
- Dave flew the form run `m10-debrief`: leg 1 in N814SX (BBJ2) KSAN → KSJC, then the 777's cockpit checks at a KLAS
  gate. He skipped flying the 777 leg and the network-off Retry ("an edge case: most of what I use needs a network
  connection"). 12 steps passed, 3 skipped, 1 failed: the review (step 9).
- **Found and fixed (each with a test that failed first):**
  - **the gear always read up**: `GEAR TOTAL PCT EXTENDED` reads 0 to 1, not 0 to 100, so leg 1's stable approach was
    stored as missed with the gear down (`CockpitMonitor.GearIsAFractionOfOne`);
  - **the timeline said "flaps handle 8"**, which Claude read as short of flaps 40; it now says "flaps 40"
    (`DebriefReview.TimelineGivesFlapsInDegrees`);
  - **Dave's corrections to the review's instructions** (D-171): ATC never in "work on", FMC altitude constraints,
    no frequency remarks, normal flare bleed-off, no technique preferences. A replay of leg 1 with the gear right
    scores 100, ★5, and the review answers each point (`docs/notes/claude-debrief.md`, about $0.05).
- The 777 loaded onto a KLAS runway once and opened a flight when it rolled; Dave chose no guard (D-170).

**Working / verified:**
- The cockpit lines follow the switches on both families (landing lights, seat belts OFF/AUTO/ON, VREF and flaps,
  autopilot); PMDG data arrives on both; all 17 parts measured on leg 1 (no skips); the review written once after
  settling; the averages strip; Flights keeps the selection.
- **The pitch sign is confirmed**: nose up is negative (-1.9 on a 100 fpm landing).
- 639 tests pass.

**Unverified or broken:**
- **Leg 1's stored debrief is wrong**: its gear was stored as up (−6 and a missed stable approach) and its review was
  written from that. **Dave chose to leave it as is** (2026-11-25): stored measurements stay as written (D-160).
- Not exercised: a real bounce, Retry with the network off (Dave: edge case), the 777's VREF in flight.
- PMDG's broadcast sends nothing until a value changes (`docs/notes/msfs-observed-behaviour.md`); harmless in a
  normal flow.

**Next step:**
- The MVP is done. Open: Dave asked for two APU checks (both families' APU is readable from PMDG's data: the 737's
  `APU_Selector` and EGT, the 777's `ELEC_APU_Selector` and `APURunning`); which two checks is his call. Then
  milestone 11 (flight replay, D-163..D-168) in a new session.

## 2026-11-25 — The app icon

**Done:**
- Dave's logo is the app icon (D-169): `icons/blocktime.ico` and `icons/blocktime.svg`, embedded in `BlockTime.exe`
  through `src/blocktime.rc`, and drawn in the sidebar in place of the "B" placeholder.

**Working / verified:**
- Debug build with no warnings, qmllint quiet. Explorer's icon read back from `BlockTime.exe` is the logo; a
  `--demo --grab` screenshot shows it in the sidebar.

**Unverified or broken:**
- Title bar and taskbar icon not looked at on screen (Qt loads `IDI_ICON1` for them).

**Next step:**
- Unchanged: milestone 10's sim test, then milestone 11 (flight replay).

## 2026-11-24 — Shaping the dashboard milestones: flight replay is milestone 11

**Done:**
- Brainstorm with Dave (no code): `docs/replay.md`, D-163 to D-168, roadmap's new "After the MVP: the dashboard".
  - **Order (D-163):** 11 flight replay, 12 the dashboard header and status lines, 13 the Pre-Flight panel, then a
    brainstorm for the in-flight panels, predictions and developer mode.
  - **Replay (D-164, D-165):** a Replay button on every Flight Summary plays the flight on Live at 1×/2×/3×/10×, through
    a second `RecorderBridge` fed from the log, read-only by its wiring. It replays today's dashboard code; recorder
    rule changes show only on flights recorded after them.
  - **Live's clock (D-166):** the bridge's `now`, never the wall clock.
  - **ATC (D-168):** dashboard code reads `atc_exchange` through one plain form, so another ATC system (BeyondATC) could
    be added later.
- **Found:** SayIntentions' pre-departure clearance and taxi routes are already in the logged `atc_exchange` lines
  (`notes/sayintentions-api.md`), so the Pre-Flight clearance card needs no probe flight.

**Unverified or broken:**
- Nothing new. Milestone 10's sim test (below) is still to fly.
- `decisions.md` has two entries numbered D-150 (the dashboard names, and milestone 9's smaller calls). Left as is
  (append-only); later references mean the dashboard one unless they say milestone 9.

**Next step:**
- Dave flies milestone 10's `m10-debrief` run. Milestone 11's plan waits until Dave is ready for it.

## 2026-11-24 — Milestone 10 built: procedure checks, landing stars and Claude's debrief (version 0.11.0)

**Done:**
- **Brainstorm with Dave** (this session): `docs/debrief.md`, D-156 to D-161. A spike wrote two versions of a debrief
  from the real KLAS → KSAN log. Dave chose approach A with Claude Opus 5.5: BlockTime's code measures and scores,
  Claude explains. ATC compliance is information only. The landing gets 0–5 stars. PMDG's broadcast is read on every
  flight. Dave's point: A also lets the scoring be tuned without paying for Claude calls.
- **Plan** `docs/plans/2026-11-24-milestone-10-debrief.md`, all 11 tasks, executed inline (D-033), TDD throughout.
  - **Recorder:**
    - a change-based `cockpit` event (landing lights, seat belts, gear, PMDG's VREF, landing flaps and autopilot), with
      PMDG's broadcast now subscribed in normal running and forwarded to `--probe`;
    - a cockpit snapshot at block out;
    - `touchdown` gains raw pitch, bank, heading and wind;
    - a `bounces` event 15 s after touchdown.
  - **Core:**
    - `flight_events` reads one flight back;
    - `debrief_measure` gives 17 measured parts or skip reasons, plus the landing;
    - `debrief_score` turns them into 12 checks, stars, score and averages, computed when shown (D-160);
    - `debrief_store` and migration 7 write them at settling, in the money's transaction;
    - `debrief_review` builds the Messages API request and parses the answer.
  - **App:**
    - `ClaudeReviewer` (HTTPS from Qt) and `ReviewWriter` (one automatic try after settling, then only Retry);
    - the summary's header shows the score and stars, with a Debrief / Flight toggle;
    - Flights gets an averages strip;
    - `claude_api_key` in settings.json is a secret.
  - **Tool:** `blocktime-debrief.exe` replays a saved log: checks, score, `--prompt`, `--claude`.
  - **Fixture:** `tests/data/flight-klas-ksan/` is the real leg in the 0.11.0 format (cabin messages removed).
- **On the real KLAS → KSAN leg the debrief scores 62, landing ★3.** Missed:
  - beacon on 2 min 43 s late;
  - seat belt sign off from taxi to 10,000 ft;
  - **17 s above 260 kt below 10,000 ft** in the descent (275 kt at 10,000 ft; the brainstorm's spike missed this);
  - STD 1 min 51 s late;
  - landing lights on 6 min after 10,000 ft.
- **Whole-milestone review** by a fresh reviewer: 0 Critical, 5 Important, 9 Minor. Fixed, each with a test that
  failed first:
  - a debrief that can't be measured or written no longer rolls back the money (and crashes at every start);
  - the 737's landing lights aren't judged without PMDG data;
  - the descent's lights window restarts at a go-around;
  - SayIntentions' nulls no longer throw while building the review;
  - pitch is stored raw and flipped in the scoring;
  - takeoff lights get 10 s of grace;
  - the cockpit snapshot at block out;
  - Retry reads 30 days of logs.
  - The deferred minors are listed under "Unverified or broken".

**Working / verified (without the sim):**
- Clean release and debug builds, no warnings; **635 tests pass**; qmllint reports nothing.
- The debug build's `--demo --grab` on a scratch copy of Dave's data shows the strip, the header and the Debrief view.
  It ran with `LOCALAPPDATA` pointed at the copy; the real `blocktime.db` is still schema 6.

**Unverified or broken:**
- **The real API works** (two calls with Dave's OK, `docs/notes/claude-debrief.md`): about 6,000 tokens in, 20 s,
  **about $0.05 a flight**, and Dave's Max plan includes $100 of API credit a month. The first review guessed the
  autopilot's height and put the 250 kt spell in the climb, so the timeline now gives heights for cockpit changes in
  the air and a line per spell above 260 kt; the second review got both right.
- **Sim checks** (form run `m10-debrief`):
  - the BBJ2's landing lights reach `landing_lights` and its runway turnoff lights don't (with PMDG's LED lights
    package, which Dave flies, there are no retractable landing lights);
  - the seat belt selector on both families;
  - the gear value while paused;
  - **the sign of `PLANE PITCH DEGREES` at touchdown** (`kSimPitchNoseUp` in `debrief_score.cpp` assumes nose up is
    negative);
  - a real bounce counted;
  - the 777's VREF and landing flaps in normal running;
  - Retry with the network off, then on.
- **Deferred minors:**
  - the log is parsed twice on the UI thread at block in;
  - the answer parser takes the first text block (a fallback response's layout is unconfirmed);
  - some skip reasons are labelled loosely;
  - the review's header lacks the planned cruise level;
  - `flight_landing`'s `off_*` columns have no both-or-neither CHECK.
- **For Dave to confirm:**
  - D-160: the tolerances, the star bands and the points;
  - D-161: the review's input, its JSON parts, one try then Retry;
  - D-162: the build's calls, including the Debrief / Flight toggle.

**Next step:**
- Dave flies the `m10-debrief` run (steps in the form and below). Then Claude reads the results and the log, tunes
  anything that's off, and the MVP is done. After that comes the Live brainstorm (`docs/roadmap.md`, "Live ideas").

## 2026-11-24 — Milestone 9 sim test: two BBJ2 legs, KSFO → KLAS → KSAN

**Done:**
- Dave flew both legs with the sim checks form (run `m9-gates`): 16 of 18 steps passed, 2 failed (s04, s16). Results
  read back from the form and checked against the event log. Findings are in `docs/notes/sayintentions-api.md` and
  `docs/notes/msfs-observed-behaviour.md`.

**Working / verified:**
- Status tiles (brake, engines), the Mach tile (on at M.70 at FL229, back to knots in the descent), parking names at
  block out and in ("Gate D6", "Gate E7", "Gate 5"), the summary's "Parked at", and the next load-in spot at KLAS
  and KSAN.
- Approach at flaps 1 on leg 2 (within 2 s). Both flap SimVars follow the PMDG 737 lever.
- `lined_up`: KLAS 08R at 4.8 nm (Dave's tap: within 5 s), KSAN 27 at 10.0 nm. Short final at 1,000 ft to touchdown
  both legs.
- The arrival gate flow end to end: SayIntentions' gate read in cruise, BlockTime's pick sent, read back.

**Unverified or broken:**
- **Gate assignment picks unusable spots (s16 failed).** "Closest to the landing runway" chose KLAS "Gate 239", a
  mid-field stand, and KSAN "Parking 70", which the scenery shows as a construction zone. Dave wants to talk about
  gate assignment before it changes.
- **A send that SayIntentions ignores still says "assigned".** At KLAS, `assignGate("239")` gave no error but
  SayIntentions kept E7A; Live said "Arrival gate: Gate 239" while ATC sent Dave to E7A.
- **Leg 1's Approach started 82 s before flaps 1**, 16 nm out, on the 3,000 ft AGL fallback over the ridge south-west
  of KLAS.
- s04: no `assigned_gate` in flightJSON before pushback (it appears once SayIntentions picks, in cruise). Not a bug.
- `getAirport` returns `[]`: the probe can go.

**Next step:**
- Done in the same session: D-155 (SayIntentions' gate stands unless a preferred or larger spot is needed; a send
  counts only when the read-back moves; the AGL fallback stays). 568 tests pass. In the next flight, check the
  arrival gate line: "Arrival gate: SayIntentions' …" with no preference set, and "Gate D14 (preferred)" at KPDX.
  Then milestone 10 in a new session (D-121).

## 2026-11-24 — Dashboard brainstorm (after the MVP), no code

**Done:**
- Brainstorm with Dave in the claude.ai chat (no Claude Code session) on the Live screen's post-MVP redesign, while
  milestone 9 waits for its sim test. Written up in `docs/dashboard.md` with two sketches (`docs/images/`), and
  decisions D-150 to D-154: the Flight Summary and the dashboard as names, Pre-Departure renamed Pre-Flight, the
  header (identity row, route arc, phase pill), three status lines, the Pre-Flight panel, and block in keeping the
  header.
- `roadmap.md` and `design.md` section 16 point to the new doc. Nothing in the code or the specs of built features
  changed.

**Working / verified:**
- Docs only.

**Unverified or broken:**
- Whether SayIntentions exposes the clearance, taxi route and frequencies (`docs/dashboard.md`, "Open before
  building"). Needs a probe flight before the clearance card is planned.
- D-151's parts marked Proposed (Claude's calls) wait for Dave's confirmation.

**Next step:**
- Unchanged: Dave's milestone 9 sim test (entry below). The departure, in-flight and arrival panels are for later
  brainstorms.

## 2026-11-24 — Milestone 9 built: gates (version 0.10.0)

**Done:**
- Plan `docs/plans/2026-11-24-milestone-9-gates.md`, all 8 tasks, executed inline (D-033). Dave's calls are D-145
  (accepted Claude's proposal), D-146/D-149 (Short final at 1,000 ft), D-147 and D-148 (approved), and two BBJ2 test
  legs.
  - **Recorder:**
    - the facility request reads each airport's parking spots, and `block_out`/`block_in` carry `parking`: the
      nearest spot within 40 m ("Gate D14");
    - telemetry gains `mach`, `flaps_te_pct` and `flaps_handle`;
    - Approach starts at the first flap extension below 10,000 ft, falling back to 3,000 ft AGL (D-142);
    - `lined_up` names the destination runway Dave is lined up with (D-143, D-145).
  - **The arrival gate (D-141, D-147):**
    - `pickGate` chooses preferred gates first, then the closest fitting spot of the right type to SayIntentions'
      landing runway;
    - FlightWatcher polls SayIntentions' local flightJSON from block out. Once SayIntentions' gate is at the
      destination, it sends `assignGate` (unless SayIntentions already chose that spot), reads it back with
      `getParking` and logs one `arrival_gate` per flight;
    - with `--probe` it logs `getAirport`'s answer once, keys removed.
  - **Database:** migration 6 adds `flight.origin_parking` and `arrival_parking`.
  - **Live:**
    - three columns (D-139);
    - the brake and each engine as green/grey tiles, and Mach from M.70 (D-140);
    - "Parked at Gate E7", the gate line, and "Final approach, runway 26L" turning into "Short final" at 1,000 ft;
    - the planned flight says where to load in, and the summary says where the flight parked.
  - **Config:** `wingspan_m` per type in catalog.yaml (required), and optional `preferred_gates` in airline.yaml.
- **After the build (Dave's asks):**
  - fixed the review's minor: a go-around now re-arms the 1,000 ft marker, so the next approach shows Short final
    again (tests `PhaseDetector.FinalApproachMarkerAgainAfterGoAround`, `FlightStages.SecondApproachAfterGoAround`);
  - every QML size now comes from Theme.qml (D-150), with no visible change; the Live, Fleet and Money grabs match;
  - Dave approved every call from the build (D-150).
- **Whole-milestone review** by a fresh reviewer: 0 Critical, 1 Important, 5 Minor.
  - Fixed, with a test that failed first: SayIntentions' gate was taken as its arrival pick as soon as it was set. At
    the gate it may be the departure gate, so it would have been answered at pushback. It now counts only within
    5 km of the destination.
- **Dave's config:**
  - `catalog.yaml` now has the wingspans; the old one is `catalog.before-m9.yaml`.
  - `blocktime.before-m9.db` is a schema 5 backup.
  - My `--demo` screenshot runs used the real `%LOCALAPPDATA%` files and migrated `blocktime.db` to schema 6 early.
    That only added the two empty columns; no other writes, nothing in `errors.log`. The backup had the columns
    dropped again, so it's a true schema 5 copy (4 flights, 44 ledger lines).

**Working / verified (without the sim):**
- Clean release and debug builds, no warnings. **565 tests pass.** qmllint reports nothing.
- `--demo --grab` shows the three columns, green engine tiles, the grey brake and "M.78" (at 150% scaling).

**Unverified or broken:**
- Everything in the sim: Dave's checks below.
- **Open questions the flight answers:**
  - what flightJSON's `assigned_gate` holds before departure;
  - whether `assignGate` takes MSFS's short names ("E7" where SayIntentions says "E7A"; "70" for a ramp) and
    replaces SayIntentions' gate on its status screen;
  - whether `TRAILING EDGE FLAPS LEFT PERCENT` (or `FLAPS HANDLE INDEX`) follows the PMDG 737's lever;
  - what `getAirport` returns.
- **Not covered by the BBJ2:** the 777's flaps (D-142). Its Approach uses the 3,000 ft AGL fallback until checked.
- **Deferred minors from the review:**
  - an `assignGate` answer arriving after an interrupt or a new block out is logged with the wrong or an empty
    `flight_id`;
  - `lined_up` has no height limit and fires once. Overflying the field along a runway axis in Descent could name
    the reciprocal runway and miss the real final. A late sidestep keeps the first name;
  - parking spots are placed assuming the airport record comes first (true on every probe flight).
- **Still unseen from milestone 8:** the banner fix (step 11), Ready with four items without GSX deboarding (step
  15), and Done for now (step 16).

**Dave's checks** are also loaded, as 19 steps with Pass/Fail, time buttons and notes, in the sim checks form
(https://claude.ai/artifact/1F8FD6v2mPrwNF2C8ai5vY, run `m9-gates`); Claude reads the results back from its database.
Two legs in N814SX (the BBJ2) in one sim session: **KSFO → KLAS as VIP airliner, then KLAS → KSAN as Charter.** N814SX is at KSFO with 6,434 lb on record, so load at least 6,134 lb.

1. **No sim.** Start `build\x64-release\BlockTime.exe --probe`. Expected:
   - v0.10.0 in the sidebar;
   - nothing new in `errors.log` (catalog.yaml now has `wingspan_m`);
   - Live in three columns (Flight progress, the panel, Events).
2. **New Flight:** N814SX, KSFO → KLAS, **VIP airliner**, then Generate and Import. Expected: "Load in at KSFO, San
   Francisco International Airport" with no gate (the last flight is from before 0.10.0).
3. **Load in at a KSFO gate** with at least 6,134 lb, and start SayIntentions with the flight. Expected:
   - Parking brake: green SET;
   - Engine 1 and Engine 2: grey OFF, each turning green ON as it starts.
4. **Before pushback**, open `http://localhost:43117/flightJSON` in a browser and note `assigned_gate` under
   `current_flight` (empty, a KSFO gate, or a KLAS gate). Don't paste the page anywhere: it has your key.
5. **Fly to KLAS.**
   - In the climb, around FL220: the airspeed tile turns into "MACH M.70".
   - In the descent: back to knots below M.66.
6. **In cruise, when SayIntentions' status window shows its arrival gate.** Expected within 30 s:
   - an "Arrival gate: …" line under Cruise, and "ARRIVAL GATE … (assigned)" in Events;
   - note the line, and whether SayIntentions' status screen changed to that gate.
   - If the line says "(it doesn't know Gate E7)", note SayIntentions' own name for the gate.
7. **Approach** starts when you set flaps 1 below 10,000 ft, not about 30 nm out. Note the time you set flaps 1.
8. **On final:** "Final approach, runway …" appears around 10 nm out once you're lined up. At 1,000 ft AGL it ends
   and "Short final" starts, ending at touchdown.
9. **Taxi to the gate ATC gives you and block in.** Expected:
   - Arrival: "Parked at Gate …";
   - the summary's top line ends "· Parked at Gate …".
   - Note which gate ATC gave and where you parked.
10. **GSX turnaround at KLAS**, then At Gate Turnaround.
11. **New Flight:** N814SX, KLAS → KSAN, **Charter**. Plan it at the gate without touching anything. Expected:
    - "Load in at KLAS, Harry Reid International Airport, Gate …" (the gate from step 9);
    - any "Not recording" banner clears within a second.
12. **Fly to KSAN.** In cruise, the arrival gate line should name a ramp ("Arrival gate: Parking …" or "… Parking
    …"). Note what SayIntentions' status screen shows.
13. **Lined up and Short final** as in step 8.
14. **Block in at the spot ATC gives.** Expected: "Parked at …".
15. **Don't use GSX deboarding.** Turn the beacon and strobes off. Expected: "Ready for shutdown or turnaround" with
    four ticks.
16. **Done for now**, then New Flight from KSAN to anywhere. Expected: "Load in at KSAN, …, Parking …". Then Cancel
    the flight.
17. Tell me when it's done. I'll read the log for the flap values, the `lined_up` distances and the `getAirport`
    answer.

**Next step:** Dave's sim test above, then fixes, then push `main` (D-121). Milestone 10 (procedure capture and
Claude's debrief) starts in a new session.

## 2026-11-24 — Milestone 8 sim test (KSLC → KLAS), banner fix

**Done:**
- **Dave's sim test** in N916SX with `--probe`: KSLC → KLAS flown and settled, then a GSX turnaround at KLAS. The second
  leg (KLAS → KSAN) was abandoned at the gate: GSX's pushback kept opening and closing the 777's cargo doors, so Dave
  quit to the menu. Dave saw on Live: the deboarding line and "Ready for shutdown or turnaround" with five items
  including "Deboarding complete ✓"; on the second leg Refuelling and Boarding under Pre-Departure with no Catering.
  He thinks the first leg showed "Pushback (GSX)" and the three KSLC services, but doesn't remember for sure.
- **Database:** flight 4 (KSLC → KLAS) has all ten phases, `pushback` 16:53:17 to `arrived` 18:05:02 (the block in),
  and boarding 16:31-16:50, refuelling 16:32-16:38, catering 16:33-16:36, deboarding 18:07-18:12. Schema version 5.
- **777 probe results** in `docs/notes/probe-flight.md`: every listed PMDG 777 value moves; the plain parking brake
  agrees with PMDG's; the FMC's distance to TOD and to destination behave.
- **Bug fixed: the "Not recording" banner went stale after a turnaround.** Live said "no flight is planned" although
  KLAS → KSAN was planned and imported. The match was rechecked only on a telemetry sample, and a parked airplane sends
  none. New `MatchReporter` (`src/match_reporter.h`) keeps the last sample, and the recorder loop rechecks it every
  pass while no flight is open, reporting only a change. Tests `MatchReporter.*` (3 failed first). Toggling the beacon
  had cleared it in the sim.
- **Ideas for milestone 9, from the flight:** D-140 (Live panel: drop Aircraft and Position, status tiles for the
  brake and each engine, Mach from M0.70 back below M0.66), D-141 (ask for the gate once SayIntentions has picked
  its own, using its landing runway), D-142 (Approach at the first flap extension), D-143 ("Final approach" when
  lined up with the runway). SayIntentions' local flightJSON has the arrival gate with its position, the STAR and the
  runway (`docs/notes/sayintentions-api.md`); there's no API access to TaxiTuner.

**Working / verified (without the sim):** clean release and debug builds, no warnings; **483 tests pass**; qmllint
reports nothing.

**Unverified or broken:**
- The KLAS → KSAN plan is gone from the database: Dave cancelled it after quitting to the menu (not a bug).
  N916SX is at KLAS with 19,920 lb.
- Not seen in the sim: Ready with four items without GSX deboarding, and "Done for now" (steps 13-14).
- The banner fix itself isn't checked in the sim: plan a flight at the gate without touching anything, and the banner
  should clear within a second.
- D-143's limits (10 nm, 10°, 0.5 nm) and dropping the 1,000 ft Live line are proposed.

**Next step:** `main` is pushed (D-121). Milestone 9 (gates) starts in a new session: its roadmap entry lists the work
and D-139..D-143; the gate fields and the open `assignGate` questions are in `docs/notes/sayintentions-api.md`. At
the end of any flight, check the three items above that the sim hasn't shown yet.

## 2026-11-24 — Milestone 8 built: GSX (version 0.9.0)

**Done:**
- Plan `docs/plans/2026-11-24-milestone-8-gsx.md`, all 7 tasks, executed inline (D-033). Dave's calls are D-134..D-137;
  Claude's GSX rules are D-138 (accepted by Dave).
  - **Recorder:** `GsxWatcher` reads GSX's five service states and the passenger totals on every flight (not only with
    `--probe`) and logs `gsx_service` on each state change. Telemetry gains `beacon` and `strobe`.
  - **`GsxTimeline`:** turns the log's GSX, block and sim session events into services with start and end, and gives
    each its leg. Live and settling both use it.
  - **Live (D-134..D-136):**
    - the Flight progress card spans the gate: the next leg's services before block out, the flight with its
      deboarding under the summary after block in;
    - "Pushback (GSX)";
    - "Ready for shutdown or turnaround" with a live checklist: engines, brake, deboarding, beacon, strobes;
    - no "Turnaround and Boarding" line.
  - **Database (D-137):** migration 5 adds `flight_phase` and `flight_service`. Settling stores the phases and the
    pre-departure services; deboarding is added when it ends (and at startup).
- **Whole-milestone review** by a fresh reviewer: 0 Critical, 1 Important, 9 Minor. Fixed, each with a test that
  failed first:
  - the `arrived` phase was never stored (it's logged just after `block_in`), so taxi-in had no end;
  - re-graded from Minor: a BlockTime restart between legs dropped the services already done from the stored flight;
  - re-graded from Minor: Ready showed at shutdown, before a GSX deboarding called after the beacon went off.
- **Backup:** `blocktime.before-m8.db` next to `blocktime.db`, made before 0.9.0 migrates it.

**Working / verified (without the sim):**
- Clean release and debug builds have no warnings. **479 tests pass.** qmllint reports nothing.
- Migration 5 ran on a scratch copy of Dave's database (3 flights) with nothing in `errors.log`.
- `--demo --grab` shows Refuelling and Boarding under Pre-Departure and "Pushback (GSX)".

**Unverified or broken:**
- Everything in the sim: Dave's checks below.
- **The checklist rows haven't been seen on screen** (the demo is in cruise); their data is tested.
- **Deferred minors from the review:**
  - after block in, if settling fails (a rates.yaml error), the card hides and the next leg's lines only show after
    the next block out;
  - after a BlockTime restart mid-turnaround, Live doesn't show the services already done (it doesn't read them back
    from the log), though they're still stored;
  - a late-settled flight's deboarding row is added at the next block in, not at once;
  - a timing row that fails its CHECK (a clock step) would block settling;
  - a new plan during the summary switching the card to the next leg has no test;
  - `INSERT OR IGNORE` also hides a CHECK failure on a deboarding row.
- **D-138 (the GSX rules):** accepted by Dave.

- **Bug found in the sim test (2026-11-24, at KLAS), to fix after the flights:** after At Gate Turnaround, Live
  showed "Not recording: no flight is planned" although KLAS → KSAN was planned (18:13:39Z) and imported. The
  recorder rechecks the match only when a telemetry sample arrives, and telemetry is requested on change, so a
  parked airplane sends none (the last came at 18:12:41Z). The banner kept the answer from before the plan; the
  summary had hidden it until the turnaround. Recording wasn't affected (block out checks the plan fresh).
  Toggling the beacon cleared it. Fix: recheck the match when the planned flight changes, with a test that fails
  first.

**Dave's checks.** Two legs in N916SX (777-300ER) in one sim session, with a GSX turnaround at KLAS: **KSLC → KLAS →
KSAN**. `--probe` also collects the 777's PMDG data, which the last flight missed (the broadcast is on now).
N916SX is at KSLC with 11,102 lb on record, so load at least 10,802 lb.

1. **No sim.** Start `build\x64-release\BlockTime.exe --probe`. Expected:
   - v0.9.0 in the sidebar and "Probe on" in the feed;
   - nothing new in `%LOCALAPPDATA%\BlockTime\errors.log` (the database moved to schema 5);
   - Fleet shows N916SX at KSLC with 11,102 lb.
2. **New Flight** for N916SX, KSLC → KLAS, then Generate in SimBrief and Import. Expected: Live shows the planned
   flight, and the Flight progress card with Pre-Departure current and no lines.
3. **Load in** at KSLC at the gate, with at least 10,802 lb, and start GSX. Expected: no GSX lines yet.
4. **GSX refuelling, catering and boarding.** Expected:
   - each line appears under Pre-Departure when its service starts working (not when you request it), shown as
     "05:34Z –" while it runs and "05:34Z – 05:39Z" when done;
   - they may overlap;
   - the feed shows "GSX refuelling performing", then "completed".
5. **Push with GSX.** Expected: Departure shows "Pushback (GSX)"; Pre-Departure turns done and keeps its three lines.
6. **Fly to KLAS.** The stages work as in 0.8.0.
7. **Block in at KLAS** (brake set, engines off). Expected: the summary, with the Flight progress card under it
   showing Arrival "Parked". If the beacon and strobes are already off, "Ready for shutdown or turnaround" appears
   with four ticks.
8. **GSX deboarding.** Expected:
   - while it runs, "Deboarding 21:05Z –" shows and any Ready line goes away;
   - when it completes, the line gets its end time and Ready comes back at that time with five items, including
     "Deboarding complete ✓";
   - switching the beacon on and off flips its tick.
9. ~~Still on the summary, request GSX refuelling for the next leg.~~ Dropped during the test (Dave, 2026-11-24):
   GSX refuels and boards from the SimBrief plan, so it can't refuel for the next leg until there's a new plan and
   GSX has reloaded it. That's what At Gate Turnaround leads to anyway.
10. **At Gate Turnaround** (after deboarding completes). Expected: the summary and the Flight progress card go away
    (no plan and no next-leg services yet), and New Flight opens for N916SX at KLAS.
11. **Plan KLAS → KSAN,** Generate in SimBrief, and Import. Expected: the card comes back with Pre-Departure current
    and no lines.
12. **Reload the plan in GSX, refuel and board with GSX, skip catering, and push with GSX.** Expected: Refuelling and
    Boarding appear under Pre-Departure as each starts; no Catering line; "Pushback (GSX)" under Departure.
13. **Fly to KSAN, and don't use GSX deboarding.** At the gate, set the brake and switch off the engines, beacon and
    strobes. Expected: Ready appears when the last of the four goes off, with four items, all ticked.
14. **Done for now.** Expected: the card goes away (no plan, no services yet).
15. **Tell Claude** the flights are done. Claude reads the database and the log:
    - each flight's phases, ending with `arrived` at its block in;
    - KSLC → KLAS: refuelling, catering, boarding and deboarding;
    - KLAS → KSAN: refuelling and boarding;
    - the 777's PMDG switch data from `--probe`.

**Next step:**
- Dave's checks above. Once they pass, `main` is pushed (D-121) and milestone 9 (gates) starts in a new session.

## 2026-11-24 — Milestone 7 sim checks passed; levels snap to the thousand

**Done:**
- **Dave flew the sim check:** N916SX (777-300ER) KSAN → KSLC with a go-around at KSLC, `--probe`, 1 h 59 min block.
  Dave: "Tests complete."
- **The FL369 finding is fixed (D-133):** a level within 90 ft of a thousand is that thousand, else the nearest
  100 ft. Dave chose 90 ft: ATC gave him 8,100 for the missed approach, which 150 ft would have read as 8,000. Three
  new tests. The KSFO replay's approach level now reads 3,000 and ends 8 s later (200 ft below 3,000, not below
  3,100).
- **Dave accepted the Proposed decisions** D-124 to D-130 and D-132's lease values.
- **The 777 data broadcast is on:** `[SDK]` `EnableDataBroadcast=1` added to `777_Options.ini` for the 77w, 77er and 77f
  (Dave's OK). Each old file is kept beside it as `777_Options.ini.before-sdk`.
- **The fuel check deferred from milestone 6 is dropped,** Dave's call: it's an edge case, tested if it ever happens
  in normal flying.
- The flight's findings are written up in `notes/msfs-observed-behaviour.md` and `notes/probe-flight.md`.

**Working / verified (in the sim, 2026-11-24, from the log):**
- Block out on the 777's brake release, matched by folder `pmdg 777-300er`. Pushback, then taxi out 3 min later.
- **Takeoff walked back** to 06:00:47 (40 kt at 06:00:54). Liftoff named KSAN 27, 1.6 m off the centreline.
- Climb at 1,050 ft. Above 10,000 and transition altitude at the right altitudes. No level-off was logged in the
  climb, pauses included.
- Cruise confirmed at 06:20:51 (shown as FL369, now FL370). The 200 nm marker, then top of descent at 07:03:58.
- **ATIS:** KSAN V at block out, W ten minutes later, KSLC B at top of descent. **ATC:** 100 exchanges, radio and
  intercom.
- Transition level, below 10,000 / approach, level-offs at 9,000 and 7,000, final approach at about 1,000 ft AGL.
- **Go-around** confirmed 10 s after it began (07:33:28), with the first approach ended there. Back to Approach at
  the missed approach level, 8,100 as ATC assigned. No touchdown from the go-around.
- **Landing:** −172 fpm, 1.14 g, runway 16R named 2.3 m off the centreline. Taxi in, then block in at the gate.
- The `altimeter` lines follow the baro: 1021.7 at KSAN, 1013.2 at 18,000 ft, 1028.1 at KSLC. `heading_true_deg` is
  in telemetry. `G FORCE` and `KOHLSMAN SETTING MB` were accepted, with no new SimConnect exceptions.
- Release build has no warnings; **416 tests pass** (one timing check skipped).

**Unverified or broken:**
- **No `probe_pmdg_777` data on this flight:** the 777's options files had no `[SDK]` section (now added). The 777's
  switches, doors, parking brake lever and FMC figures (D-120) wait for the next 777 flight with `--probe`. Nothing
  in milestones 7–8 needs them.
- **The 777 never sets `KOHLSMAN SETTING STD`;** STD shows as 1013.2. Whoever uses the `altimeter` lines (milestone
  10's analysis) treats 1013.2 as STD. The 777 has one baro setting: Dave set both knobs, only the captain's display
  shows it, and the first officer's knob changes the captain's number.
- **The 737 altimeter check is dropped** (Dave): the 737 also locks both baro knobs to one value, so there are no
  separate sides to tell apart.

**Next step:**
- **Milestone 7 is closed; `main` is pushed (D-121).** Milestone 8 (GSX) starts in a new Claude Code session from
  this entry.

## 2026-11-23 — Milestone 7 built: phases and the six stages (version 0.8.0)

**Done:**
- Plan `docs/plans/2026-11-23-milestone-7-phases-and-stages.md`, all 11 tasks, executed inline (D-033):
  - **Phases** (`PhaseDetector`, D-124): pushback to arrived, plus level-offs, step climbs and go-arounds. Tuned and
    tested on Dave's KBFI→KPDX and KPDX→KSFO flights, replayed from the event log. Holds count only active time: a
    freeze or a pause adds nothing (D-058, D-130).
  - **Markers:** 10,000 ft, the transition altitude and level, 200 nm out, final approach.
  - **Runways** (D-126): named by the recorder from the ground roll and the sim's runways, at liftoff and at taxi in.
  - **Touchdown** (D-125): from sim-frame samples below 300 ft. The rate is the last airborne frame's; the g is the
    peak in the second after contact.
  - **`FlightTracker`:** the recorder's per-flight glue, which turns all of the above into log events.
  - **Altimeter settings** (D-123): logged at block out and on every change.
  - **True heading** in telemetry, logged only (D-129).
  - **SayIntentions** (D-123, D-127): the ATC log every minute and at block in, and the origin's and destination's
    ATIS, through a queue the recorder thread writes. An exchange is logged again if its reply arrives late.
  - **Live:** a Flight progress card with the six stages, and the phase in the Flight card (D-128). `--demo` shows a
    made-up departure.
- **Whole-milestone review** by a fresh reviewer: 0 Critical, 1 Important, 7 Minor. Fixed, each with a test that failed
  first:
  - a long pause mid-climb could log a level-off, or an early cruise, that never happened: the sim answers the
    heartbeat while paused;
  - the destination ATIS was skipped on a flight that went from Cruise straight to Approach (re-graded from Minor).
- **Docs:** recorder.md (the phase rules as built, every new event, runway naming, the app's log lines), design.md
  §13.5, README, the roadmap. D-130 records the calls made while building.

- **After the build, at Dave's request:**
  - **Two starting fleet slots** (D-131): slot 3 comes at 10 h.
  - **Lease rates cut to about a sixth** (D-132): BBJ2 $150k, 777-300ER $385k. Dave's data was changed to match:
    - the new catalog was copied in;
    - N814SX's stored rate was set to $150k from its next month (past months stay as charged);
    - backups were made first (`blocktime.before-777.db`, `airline.before-777.yaml`, `catalog.before-777.yaml`).
  - **N916SX, a 777-300ER** (SimBrief 730097_1791150052995, fin 713), was added to `airline.yaml`: delivered, at KSAN,
    leased 2026-11-23, free-flight number 713, in a new "Widebody" fleet. It's leased at the next start. A rehearsal
    on a scratch copy showed it Parked at KSAN with 0 lb, "2 of 2 slots in use · slot 3 at 10 h", and cash
    $3,719,840 after its first $385,000 month.
  - The catalog's 777-300ER Standard airframe takes N916SX's SimBrief limits: 7,000 ft minimum runway, MLW 554,000 lb,
    max payload 152,320 lb. Its 42 + 328 seat split and its holds stay estimates, sized to SimBrief's 370 passengers
    and 82,020 lb of cargo.

**Working / verified (without the sim):**
- Clean release and debug builds have no warnings. **414 tests pass** (one timing check skipped). qmllint reports
  nothing.
- The app started on a scratch copy of the data folder, with nothing in `errors.log`. `--demo --grab` showed the
  Flight progress card as designed.

**Unverified or broken:**
- **Sim check findings (N916SX KSAN → KSLC, 2026-11-24, in progress):**
  - The Flight progress card appeared at block out and tracked every phase and marker correctly so far.
  - **To fix after the flight:** the cruise read "Cruising at FL369" while Dave held FL370 (36,994, then 37,001). The
    level is the mean of its 20 s window, which still held the end of the climb (logged `alt_ft` 36,900). Fix: snap a
    level to the nearest 1,000 ft within 150 ft of it, else round to 100 as now. It also turns the KSFO replay's
    3,100 ft approach level into 3,000.
- Everything that needs the sim: Dave's checks below.
- **SimVar names not seen working yet:** `G FORCE` (touchdown), `KOHLSMAN SETTING MB/STD` driven by PMDG, and `PLANE
  HEADING DEGREES TRUE`. Heading is the only addition to the main telemetry: if the sim refused it, telemetry would
  stop, which the first minute in the sim would show.
- **Proposed decisions for Dave:** D-124 (phase numbers), D-125 (touchdown), D-126 (runway naming in the recorder),
  D-127 (web results through the recorder thread), D-128 (stages), D-129's true-not-magnetic heading, and D-130 (the
  calls made while building).
- **Deferred minors from the review:**
  - Flight events are shown even when their log write fails (a failing disk only).
  - With no plan imported, "Level at FL240" and "Cruising at FL240" overlap on Live: the level is ended at the time
    cruise is confirmed, which the cruise line backdates.
  - An empty ATIS (no letter, no text) is logged once per airport.
  - `FlightTracker.InterruptForgetsTheFlight` doesn't interrupt with fast sampling on.
  - Touchdown time and the g window are ±0.1 s (frames are stamped when the loop reads them).
- **Not checked:** the Live page at the smallest window size.

**Dave's checks.** One recorded flight, Dave's choice: **N916SX, the 777-300ER, KSAN → KSLC** (about 550 nm, so the
200 nm marker fires). It also covers the 777 half of the next probe flight (end of `docs/notes/probe-flight.md`).
Left for a later BBJ2 flight:
- **the fuel check** deferred from milestone 6: N916SX has 0 lb on record, so it can't be refused for fuel;
- **the 737 side of the altimeter check** (D-123 asks for both families).

N916SX starts with 0 lb on record, so its first flight is charged for all the fuel loaded.

1. **No sim.** Start `build\x64-release\BlockTime.exe --probe`. Expected:
   - v0.8.0 in the sidebar and "Probe on" in the feed;
   - Fleet shows N916SX at KSAN, Parked, and "2 of 2 slots in use · slot 3 at 10 h";
   - Money shows "Lease N916SX" for $385,000.

   The old plan XLY8 KSFO–KLAS (from the discarded leg) is still waiting: **cancel it on Live** first. Then select
   N916SX on Fleet, New Flight to KSLC, generate on SimBrief and import the plan.

   While BlockTime is open, make the window as small as it goes and look at Live: nothing should be cut off.
2. **Load in.** Start SayIntentions, then MSFS, and load the PMDG 777-300ER at KSAN. Expected:
   - no "Not recording" banner (the type is matched by its folder, `PMDG 777-300ER`, D-112);
   - telemetry flowing (the live values move): this proves `PLANE HEADING DEGREES TRUE` was accepted;
   - no `simconnect_exception` naming `G FORCE`, `KOHLSMAN` or `runways request` in the log.
3. **At the gate.**
   - **Altimeter:** set a different baro on the captain's and first officer's side once, then press STD on each and
     back. Expected: `probe_altimeter` lines following each knob and STD button.
   - **Switches:** work the lights, seatbelt signs and APU. Expected: `probe_pmdg_777` values moving with each.
   - **GSX turnaround** (catering, refuelling, boarding). Expected: `DOOR_state` values in `probe_pmdg_777`.
4. **Push and taxi with GSX.** Expected:
   - block out after the push release, which also shows how `BRAKES_ParkingBrakeLeverOn` and the plain
     `BRAKE PARKING POSITION` behave on a 777 release;
   - in Flight progress, Departure shows "Pushback" from the brake release, then "Taxiing to runway" from when you
     start moving after the push;
   - the Flight card shows "Pushback", then "Taxi out";
   - feed lines PUSHBACK and TAXI OUT.
5. **Takeoff.** Expected:
   - "Takeoff roll" starting when you added power, not when you passed 40 kt;
   - "Takeoff" and, in Climb, "Departed runway 27" (or whichever runway you used);
   - the feed: TAKEOFF, LIFTOFF 27, CLIMB.
6. **Climb.** Expected:
   - "Above 10,000 ft" and "Passed transition altitude";
   - for any ATC level-off, "Level at …" with the phase reading "Climb — level at …";
   - **pause test:** pause for 2 minutes mid-climb (Escape or active pause), then carry on. Expected: no "Level at"
     line from the pause.
7. **Cruise.** Expected: "Cruising at FL3xx" when you level at the planned altitude, and "200 nm from destination".
   A step climb, if ATC gives one, shows "Step climb to …".
8. **Descent and the first approach.** Expected, in order:
   - "Top of descent";
   - "Passed transition level" (set the QNH there, so the `altimeter` lines show it);
   - "Below 10,000 ft", "Approach", "Final approach" (at 1,000 ft above the ground; it shows once per flight).
9. **Go-around (Dave wants the practice).** Go around from short final, ideally below 300 ft, fly the missed
   approach and level at its altitude. Expected:
   - about 10 s into the climb, a "Go-around" line, and the Flight card reads "Go-around";
   - the first "Approach" line ends where the go-around began;
   - about 20 s after you level off, a new "Approach" line and "Level at …" (the missed approach altitude), with the
     Flight card reading "Approach — level at …";
   - no touchdown and no "Landed" yet.
10. **Second approach and landing.** Expected:
    - "Landed on 34R, −NNN fpm" (or the runway you used) with a believable rate (compare with what you felt);
    - a TOUCHDOWN feed line with the rate and g (one only, from this landing);
    - "Taxiing to gate".
11. **Gate.** Note the gate SayIntentions gives you and exactly how it writes its name ("B14" or "B 14"). Park, set
   the brake and shut down. Expected:
   - the summary as in milestone 6;
   - Arrival shows "Parked" in Flight progress until the summary replaces it.

   Then **deboard with GSX** (probe: the deboarding states and counts, and `DOOR_state`).
12. **No sim.** Send the day's log files (`events-YYYY-MM-DD.jsonl`). I'll check:
    - `atis` lines for KSAN before takeoff and KSLC after top of descent;
    - `atc_exchange` lines matching SayIntentions' own history;
    - `altimeter` lines against the knobs;
    - `heading_true_deg` in telemetry;
    - the FMC figures (`FMC_DistanceToTOD_nm` counting down to 0, D-120);
    - the touchdown, and the 777's switches, doors and parking brake;
    - the go-around: `phase_changed` to `go_around` and back to `approach`, and the touchdown samples turning off when
      you climbed through 500 ft and back on below 300 ft.

**Next step:**
- Dave's checks above and his answers on D-124..D-130. Then close milestone 7: push `main` (D-121). Milestone 8 (GSX)
  starts in a new session.

## 2026-11-23 — Milestone 7 planning (docs and test fixtures only)

**Done:**
- **Plan:** `docs/plans/2026-11-23-milestone-7-phases-and-stages.md`, 11 tasks, version 0.8.0. It covers:
  - the phase rules;
  - markers, runways and touchdown;
  - `FlightTracker`, the recorder's per-flight glue;
  - the ATIS and ATC logging (D-123);
  - the six stages on Live.
- **Tuned on real data:**
  - The phase rules were prototyped on Dave's KBFI→KPDX and KPDX→KSFO flights from the event log.
  - Those flights are now replay fixtures (`tests/data/replay-*.csv`). The plan's expected times come from that run.
  - The runway method was checked on the same rolls: 14R, 10R, 10R and 28R, each 1–4 m off the sim's centreline. The
    runways are fixtures too (`tests/data/runways-*.json`).
- **SayIntentions docs checked:** `getCommsHistory` entries carry an integer `id`, so the dedupe is by `id` (D-127).
- **Claude's calls, all Proposed:**
  - D-124: the phase numbers, including a 20 s level hold instead of recorder.md's suggested 30–60 s;
  - D-125: touchdown from sim-frame samples near the ground;
  - D-126: the recorder names the runways;
  - D-127: web results reach the log through the recorder thread;
  - D-128: the six stages built from the log's events.

**Working / verified:**
- No code changed.

**Unverified or broken:**
- Whether PMDG drives `KOHLSMAN SETTING MB/STD` (D-123): milestone 7's sim checks.
- Whether the sim accepts `G FORCE` in the touchdown definition. If it doesn't, only that request fails.

**Next step:**
- Dave reviews the plan and D-124..D-128. Then execute it (executing-plans, D-033) from Task 1.

## 2026-11-23 — Probe gets the FMC and more 777 fields; milestone 6 closed

**Done:**
- **The probe's PMDG halves now log more fields** (`src/pmdg_probe_common.h`, both `pmdg_probe_*.cpp`):
  - both families: the aircraft model and the FMC's figures (D-120). Those are the distances to top of descent and to
    destination in whole nm, the cruise altitude, V-speeds and flaps, the transition altitude and level, and the
    flight number;
  - the 777 adds window heat, the APP light, `APURunning` and `WheelChocksSet`;
  - the 737's APU EGT is rounded to 10°, because whole degrees logged a line every second the APU ran.
- **Tests:** two for the shared FMC helper, using a stand-in struct (the PMDG headers aren't committed).
- **The gate name:** Dave confirmed SayIntentions called the KPDX gate "D14", maybe "D 14". The sim's parking
  `name` 15 (Gate D) + `number` 14 gives that name. This is recorded in `docs/notes/probe-flight.md` and design.md §17.
- **Next probe flight:** `docs/notes/probe-flight.md` now ends with what it should check. That's the 777, the FMC
  figures, GSX deboarding and the D14 space.
- **Milestone 6 is closed:** pushed to `origin/main`, as one Claude Code session per milestone (D-121).

**Working / verified:**
- Clean release and debug builds have no warnings; both PMDG halves compiled. **335 tests pass** in each:
  blocktime-tests 269 (one timing check skipped) and blocktime-qt-tests 66.

**Unverified or broken:**
- The new probe fields haven't been read in the sim.
- Carried over from the entries below:
  - the fuel check at release (milestone 6's step 5);
  - the review's deferred minors;
  - the 777 and GSX deboarding.

**Next step: milestone 7, in a new Claude Code session.**
- **What it is:** phases and the six stages (`docs/roadmap.md`): the phase rules in `docs/recorder.md` (with D-058),
  touchdown capture, and design.md §13.5's six stages and sub-events.
- **Where to start:** the start-of-session checklist in `CLAUDE.md`, then `superpowers:writing-plans`. Save the plan
  under `docs/plans/`.
- **Runways:** the sim's runways can name the departure and arrival runway from the ground roll. The method and its
  margins are in `docs/notes/probe-flight.md`, results item 4.
- **Also in milestone 7 (D-123):** start logging what milestone 10's analysis needs:
  - the SayIntentions ATC log;
  - the origin and destination ATIS, in the phases that use them;
  - the altimeter settings.

  The fetch timing and the dedupe method are settled in D-123 (Dave confirmed them).
- **The probe now logs the altimeter settings** (`probe_altimeter`) and PMDG's hPa selector. Any flight with
  `--probe` before milestone 7 is planned would show whether PMDG drives the sim's altimeter SimVars. Otherwise
  milestone 7's first sim check does.
- **Its sim checks** should take in the next probe flight (the list at the end of `probe-flight.md`) and the
  deferred fuel check.

## 2026-11-23 — Milestone 6 sim checks passed; the first probe flights read

**Done:**
- **Dave's sim checks.** Dave ran the milestone 6 checks. He flew the delivery leg to KPDX instead of KSAN, and the
  VIP leg KPDX → KSFO, to keep the flights short.
- I checked the results against the event log and the database.
- The probe data went into `docs/notes/probe-flight.md`, `msfs-observed-behaviour.md`, recorder.md (GSX states) and
  design.md §17.

**Working / verified (in the sim, 2026-11-23):**
- **Wrong aircraft.**
  - The Soxxly 737-800's release at KBFI was refused as `wrong_aircraft_type`, and no flight opened.
  - The BBJ2 then matched by folder `pmdg 737-800bbj2`, which confirms D-112 for the BBJ2.
- **Delivery KBFI → KPDX.**
  - `block_out` carried `planned_flight_id` 1, and the flight settled at block in.
  - The money:
    - fuel: 10,790 lb from 0 on record, $4,425;
    - landing fee $660, ATC $115, pilots $325, maintenance $195;
    - total $5,720.
- **VIP KPDX → KSFO.**
  - Fuel was charged only on what was added: 14,679 out − 7,501 on record = 7,178 lb, $2,945 (D-109).
  - VIP fares were $18,025 against $7,465 of costs.
- **Discarded third leg at KSFO.**
  - Leaving after BLOCK OUT logged `flight_interrupted`.
  - The plan (VIP, flight 8) is still waiting.
  - No money lines were added, and N814SX stayed at KSFO.
- **The database:**
  - flights 1 and 2, with the plan's runways (14R → 10R, 10R → 28R), which were the runways flown;
  - N814SX at KSFO with 6,434 lb, the shutdown fuel;
  - no longer awaiting delivery;
  - cash $4,104,840 = $4.1M − $5,720 + $10,560;
  - `user_version` 4, integrity ok, and `errors.log` empty.
- **The probe:**
  - The GSX states and passenger counts read.
  - Every PMDG 737 switch on the list reads.
  - The parking spots give gate names: Gate D 14 at both KPDX and KSFO.
  - The runway data names the takeoff and landing runway from the ground roll, without doubt.

**Unverified or broken:**
- **The fuel check at release** (step 5's "Not recording: load at least … lb") wasn't tried. Save it for a future
  flight: release with less than the fuel on record minus 300 lb, and expect the banner and a `NOT RECORDING
  fuel_below_record` line.
- **Still open from the probe:**
  - the 777, which hasn't been flown with the probe, including its parking brake;
  - GSX deboarding, which wasn't used;
  - the parking spots' `suffix` values;
  - whether SayIntentions called the KPDX and KSFO gates D14.
- The deferred minors from the milestone 6 review (in the entry below) are unchanged.

**Next step:**
- Plan milestone 7 (phases and the six stages) with what the probe found. The departure and arrival runways can come
  from the ground roll against the sim's runways.

## 2026-11-23 — Milestone 6 built: record the planned flight (version 0.7.0)

**Done:**
- Plan `docs/plans/2026-11-23-milestone-6-record-the-planned-flight.md`, all 10 tasks, executed inline (D-033):
  - **`rates.yaml`** (D-107): every fare and cost rate and the fuel price, read when New Flight opens and at settling.
  - **Schema 4:** `flight`, `flight_cabin`, `flight_plan`, `flight_money_line`, 17 money categories, and each type's
    `sim_folder` (D-112, D-115).
  - **The matching check:** the type by the loaded aircraft's folder, within 3 km of the origin, and fuel of at least
    the amount on record minus 300 lb. A refused release logs `block_out_refused`; a matched `block_out` carries its
    `planned_flight_id`.
  - **The Not recording banner** on Live, from the recorder's own check.
  - **Settling** reads the flight from the log, on every block event and at startup, in one transaction (D-109,
    D-113).
  - **Fleet:** slots from hours (D-083, D-114), and the Flights and Hours columns are back.
  - **Live:** after an interruption the plan stays, with a notice (D-108). After block in it shows the summary, with
    At Gate Turnaround and Done for now.
  - **Flights** lists the settled flights from the database, each with the same summary (D-111).
  - **`--probe`** for the test flights (D-116, `docs/notes/probe-flight.md`). The release build includes the PMDG
    halves, from the headers in Dave's PMDG install.
  - **`--grab <png> [--page n]`** renders a screen offscreen, so screens can be checked without taking over the
    desktop (`docs/notes/qt-setup.md`).
- **Whole-milestone review** by a fresh reviewer: 0 Critical, 2 Important, 9 Minor. Fixed, each with a test that
  failed first (D-117):
  - a release refused before the sim matched now keeps a "set the parking brake, then release it" banner (otherwise
    the flight could be lost without a word);
  - no settling at the built-in rates when `rates.yaml` can't be read;
  - Cancel flight is hidden, and refused, while recording;
  - no "no flight is planned" warning over a summary;
  - the startup summary no longer depends on the tracks arriving.
- **Docs:**
  - README: the screens, `rates.yaml`, the catalog upgrade, `--probe`;
  - design.md §6, §11, §13.4, §13.7, §13.8 and §14;
  - recorder.md (matching, events), database.md (schema 4 and its processes), the roadmap;
  - D-108..D-117.

**Working / verified (without the sim):**
- Clean release and debug builds have no warnings. **333 tests pass:** blocktime-tests 275 (one timing check
  skipped) and blocktime-qt-tests 58. qmllint reports nothing.
- **Scratch run.** I used a scratch copy of Dave's data folder, with a hand-written log of the KBFI–KSAN delivery
  flight:
  - migration 4 ran, and the flight settled at startup;
  - N814SX ended up at KSAN with 9,400 lb on board, no longer awaiting delivery, with 2.8 h;
  - cash: $4,087,945, which is $4.1M minus $12,055 of costs;
  - Live, Flights, Fleet and Money looked right, checked with `--grab`.
- The probe builds with and without the PMDG headers. Without the sim it logs nothing extra.

**Unverified or broken:**
- Everything that needs the sim: Dave's checks below.
- Dave confirmed D-117 (the four review fixes) on 2026-11-23. No decision is Proposed now.
- **Deferred minors from the review:**
  - At startup, the lease settle runs before the flight settle. A lease month that falls due between block in and a
    restart is checked against cash without that flight's money. This only matters with very little cash.
  - A diverted summary's title reads "KBFI → KSHT (planned KSAN)" rather than "Diverted to KSHT". The Flights row
    says "diverted to".
  - With one planned flight at a time, its row id is normally 1. "Reused id" is the usual case; the `planned_at`
    guard handles it. The docs call it rare.
  - A `block_in` held by the outbox (D-049) settles only at the next block event or start.
  - No test for a failure partway through the money lines. The rollback is correct by reading.
  - Finding the flown flight reads up to 7 logs on the GUI thread at block in and at startup.

**Dave's checks.** At Dave's request the planned delivery flight was removed from his database before testing, so the
checks start from New Flight. His database was backed up first as `blocktime.before-m6-tests.db`, next to it. The
steps are ordered to need one sim session.

1. **No sim. Copy the new catalog and the rates file, then start BlockTime with the probe:**
   `Copy-Item config\catalog.yaml, config\rates.yaml "$env:LOCALAPPDATA\BlockTime\"`, then
   `build\x64-release\BlockTime.exe --probe`. Expected:
   - v0.7.0 in the sidebar, and no notices;
   - Fleet: "0.0 h flown · 1 of 1 slots in use · slot 2 at 10 h", and N814SX with 0 flights and 0.0 hours;
   - Live: no planned flight;
   - the event feed says "Probe on".

   Then, on Fleet, select N814SX and click New Flight. Plan the delivery flight to KSAN, press Generate on SimBrief,
   and click Import Active SimBrief Plan. Expected: Live shows XLY8 KBFI → KSAN, "Waiting for sim".
2. **Sim, wrong aircraft.** Start MSFS and load the PMDG 737-800 (Soxxly) at KBFI. Expected: "Not recording: you're
   in a 737-800; this flight expects the 737-800 BBJ2 N814SX." Release the parking brake and taxi a few metres.
   Expected: a "NOT RECORDING wrong_aircraft_type" feed line, and no flight. Exit to the main menu.
3. **BBJ2 at the wrong airport.** Load the BBJ2 at KSEA. Expected: "Not recording: you're at KSEA; load in at KBFI."
   Main menu again.
4. **The delivery leg.** Load the BBJ2 at KBFI. Expected: the banner goes. This confirms D-112 for the BBJ2.
   - If the startup profile released the brake before the sim matched, the banner instead says to set the brake and
     release it. Do that.
   - Fly KBFI → KSAN with GSX. Note the gate SayIntentions' ATC gives you at KSAN.
   - At block in, expected:
     - the summary: fuel, landing fee, ATC, pilots and maintenance, with the total;
     - Money: cash down by that total;
     - Fleet: N814SX at KSAN with the fuel left at shutdown, Parked (no longer awaiting delivery), 1 flight and its
       hours.
5. **Turnaround and the fuel check.**
   - Click At Gate Turnaround. Expected: New Flight for N814SX at KSAN.
   - Plan a short VIP leg (KLAX is about 100 nm), generate and import the plan.
   - Release the brake with less fuel than N814SX had at block in, minus 300 lb. Expected: "Not recording: load at
     least … lb of fuel", and a "NOT RECORDING fuel_below_record" line.
   - Refuel, set the brake, release it and fly the leg. Expected: a VIP summary whose Fuel line charges only the fuel
     you added.
6. **A discarded flight.**
   - Plan one more leg and push back until the feed shows BLOCK OUT. Expected: Cancel flight is gone while recording.
   - Exit to the main menu. Expected: "… interrupted and discarded", the plan still waiting, the airplane where it
     was, and no new money lines.
7. **No sim.** Expected:
   - Flights lists exactly your two flights, each with its summary and map;
   - after closing and reopening, everything is the same.

   Then send the day's log file (`events-YYYY-MM-DD.jsonl` in the log folder), so the probe's GSX, PMDG and airport
   data go into `docs/notes/probe-flight.md`.

**Next step:**
- Dave's checks above. Then milestone 7 (phases and the six stages), planned with what the
  probe found.

---

## 2026-11-23 — Milestone 6 planning (docs only)

**Done:**
- Found how to tell the PMDG variants apart (D-088's open question) without a probe flight:
  - each variant has its own SimObjects folder in Dave's Community folder;
  - every Soxxly livery points at its variant's folder;
  - the logs show MSFS reporting that base folder when a livery loads.

  So the type check compares the folder (D-112).
- Settled with Dave:
  - an interrupted flight keeps its planned flight (D-108);
  - settled money uses the actual block time and the fuel added, with the rest as previewed (D-109);
  - 300 lb of fuel slack (D-110);
  - Flights lists the settled flights from the database (D-111).
- Claude's calls, all **Proposed**:
  - the folder rule (D-112);
  - settling from the log, with the nearest airport as the arrival (D-113);
  - hours counted from flights, with slots enforced (D-114);
  - the flight tables (D-115);
  - `--probe` (D-116);
  - D-110's mechanism (the shutdown fuel is the fuel on record; the check runs at the release).
- Plan: `docs/plans/2026-11-23-milestone-6-record-the-planned-flight.md` (10 tasks, version 0.7.0). It includes
  D-107's `rates.yaml`.

**Working / verified:**
- No code changed.

**Unverified or broken:**
- D-112 for the BBJ2 specifically: the first sim check of milestone 6 confirms it.
- The GSX L:var names in Task 9 come from community tools; the probe flight confirms them.

**Next step:**
- Dave reviews the plan and the Proposed decisions. Then execute it (executing-plans, D-033) from Task 1.

---

## 2026-11-23 — Milestone 5 built: New Flight and plan (version 0.6.0)

**Done:**
- Plan `docs/plans/2026-11-23-milestone-5-new-flight-and-plan.md`, all 8 tasks, executed inline (D-033):
  - **Airplane limits** (D-100): defaults on each catalog airframe, overridable per airplane, copied at lease time.
    N814SX gets them at the next start.
  - **Schema 3:** limits, the planned flight with its cabins, and the imported SimBrief plan. Each airplane also gets
    a default free-flight number (D-106, added mid-task at Dave's request).
  - **Loads** (design.md §9) and **pricing** (§10–12), each line rounded to $5.
  - **SimBrief:** the dispatch URL (cargo in thousands, from Dave's check) and the OFP parser, with the import check
    (D-105).
  - **SayIntentions:** getWX runways.
  - **The planned flight and the New Flight draft:** toggles never re-roll.
  - **Qt models** behind a `Planner` interface, plus `QtPlanner` (Qt Network).
  - **Screens:** a New Flight dialog from Fleet, and the before-departure panel on Live.
- Whole-milestone review by a fresh reviewer: 0 Critical, 2 Important, 8 Minor. Both Important findings are fixed,
  each with a test that failed first:
  - Plan flight no longer completes after Cancel, or for another airplane if New Flight is reopened while the runways
    are on their way.
  - A wrong SayIntentions key now says so instead of looking like "no ATIS".
- Docs:
  - README: a "Keys and IDs" section, New Flight, and the upgrade note for `catalog.yaml`. The old map-key command
    overwrote all of `settings.json`, so it's gone.
  - `database.md` (built), `CLAUDE.md`, `design.md` §13.1, `docs/notes/simbrief-api.md` (the cargo unit).
  - D-106.

**Working / verified (without the sim):**
- Clean release and debug builds have no warnings. **265 tests pass:**
  - blocktime-tests 225, of which one timing check is skipped;
  - blocktime-qt-tests 40.
- qmllint reports nothing.
- On a scratch copy of Dave's data folder:
  - migration 3 ran, and N814SX got 7,000 / 146,300 / 190 / 55 / 36,113;
  - the app started with a seeded planned flight on the Live page and no QML errors in `errors.log`.
- **Dave's checks, 2026-11-23:**
  - Checks 1–8 and 10 passed. They used KBLI (6,700 ft) for the runway test, since KMYF isn't in the imported data.
  - So did the real SayIntentions runways (14R → 27), the dispatch page, and a real import (FL410, 2h 52m, burn
    10,493 lb). That confirms the OFP's time formats.
  - Check 9 found the Live page's bottom cards clipped when a flight was planned. **Fixed** in c2bb1b5: the page
    scrolls when it doesn't fit (with a scroll bar only then), and the planned-flight block collapses to its title
    line. The debug build launched cleanly with it, but Dave hasn't looked at it yet.

**Unverified or broken:**
- **The layout fix (c2bb1b5)** needs Dave's eye:
  - with the block expanded and collapsed;
  - at the smallest window size and full screen.

  The release build was relinked after Dave closed BlockTime: 265 tests pass and there are no warnings. At 1100 px
  wide, the live tiles' labels elide ("INDICATED …"); that predates milestone 5.
- **Idea for later (Dave, not needed for the MVP):** Fleet rows don't look clickable until one is selected. Claude's
  recommendation:
  - rows highlight on hover;
  - each row ends in a "⋯" menu whose first item is New Flight (later: return the lease, set the default flight
    number);
  - the header's New Flight button stays for the selected row.

  Dave agreed that an always-enabled New Flight asking which airplane would only duplicate the row menu. The hover
  highlight was cheap, so it's built now (below).
- **Polish from Dave's re-check, built:**
  - Fleet rows light up under the mouse, with a hand cursor.
  - The collapse button is a circle with a lighter icon.
  - Copy route gives Navigraph's form, `KBFI/14R <route> KSAN/27`. SimBrief's route alone couldn't be pasted
    (`SimBrief.RouteWithRunways`, test first).
  - The release build has no warnings and 266 tests pass; qmllint is clean.
  - Dave checked all three on 2026-11-23, along with the scroll and collapse fix: all work.
- **Deferred minors from the review:**
  - If the flight is cancelled during an import, `busy` stays set. It's invisible, since the panel hides.
  - `PlannedFlightModel::flightChanged` is connected to nothing.
  - New Flight does nothing (no message) for a returned airplane.
  - A planned flight outlives its airplane being returned for an unpaid lease.
  - The dialog's modal overlay colour isn't a Theme token.
  - Two new QML files lack `pragma ComponentBehavior: Bound`, like `PrimaryButton`.
  - The Import button stays primary after the plan is in.
  - `redact()` doesn't catch a percent-encoded key.
- **Proposed, for Dave to confirm:** D-103, D-104, D-105, and D-106's storage (re-read from `airline.yaml` at every
  start).

**Dave's checks (no sim needed for any of them):**
1. Copy the new catalog over yours. It's unchanged from the repo's old one apart from the new `limits`:
   `Copy-Item config\catalog.yaml "$env:LOCALAPPDATA\BlockTime\catalog.yaml"`. In `airline.yaml`, add
   `flight_number: 8` (or your number) under N814SX. In `settings.json`, add `simbrief_user_id`,
   `sayintentions_api_key` and `sayintentions_developer_key` (README, "Keys and IDs").
2. Start `build\x64-release\BlockTime.exe`. Expected: Fleet and Money as before, no notices, and `errors.log` with
   only its "started" line.
3. On Fleet, select N814SX and click New Flight. Expected: only "Delivery flight: no passengers or cargo", and the
   flight number filled in.
4. Type KSAN. Expected:
   - costs only: landing fee $660, ATC about $920, pilots and maintenance;
   - a negative total with "+ fuel";
   - "N814SX ends up at KSAN".

   Then try an airport with a runway shorter than 7,000 ft. Expected: the runway message, and Plan flight disabled.
5. Check that nothing in the dialog is clipped. Then click Plan flight. Expected:
   - the browser opens SimBrief's dispatch page with KBFI, KSAN, XLY and your number, N814SX's airframe and 0
     passengers;
   - the ATIS runways, if SayIntentions has them (note whether origin and destination runway stuck);
   - the app switches to Live: "Waiting for plan", "Load in at KBFI, Boeing Field", and the runway line.
6. Click Import Active SimBrief Plan before pressing Generate. Expected: a message that the latest plan is older or
   for another route. Then press Generate on SimBrief and Import again. Expected:
   - "Imported the plan generated HH:MMZ" and the plan line (FL, block time, burn);
   - the route;
   - an estimate that now has a Fuel line;
   - "Waiting for sim".
7. Click Copy route and paste it into Navigraph Charts.
8. Close and reopen BlockTime. Expected: the same planned flight on Live, with its plan.
9. Shrink the window to its smallest. Expected: the Live panel and Fleet stay readable.
10. Click Cancel flight and confirm. Expected: the panel goes, and Fleet's New Flight is enabled again. Planning the
    delivery flight again for milestone 6 is fine either way.

**Next step:**
- **Milestone 5 is done:** all of Dave's checks pass, including the layout fix and the polish.
- Milestone 6 (record the planned flight) starts in a new session: write its plan (`docs/roadmap.md`, milestone 6).
  Include **D-107**: move the fare and cost rates and the fuel price into `rates.yaml`, read when New Flight opens
  (Dave chose milestone 6 for it).
- Dave confirmed D-103..D-107 on 2026-11-23, and chose to keep SayIntentions' runway guess for airports without an
  ATIS (D-105). No decision is Proposed now.
- The deferred review minors are listed above.

---

## 2026-11-23 — Milestone 5 planning (docs only)

**Done:**
- Researched SimBrief's dispatch page and OFP fetch, and SayIntentions' `getWX`. Results are in
  `docs/notes/simbrief-api.md` and `docs/notes/sayintentions-api.md`. Two surprises:
  - SimBrief asks apps not to poll the OFP endpoint.
  - The first part of a SimBrief airframe id isn't the pilot's id; `simbrief-airframes.md` is corrected.
- Settled with Dave:
  - the MVP is for him, not production, so config-file code gets the happy path only (D-099, also in `CLAUDE.md`);
  - airplane limits are airframe defaults, overridable per airplane (D-100);
  - an Import Active SimBrief Plan button replaces polling (D-101, supersedes D-070's polling);
  - the flight number is typed each time (D-102).
- Claude's calls, all **Proposed**:
  - the planned flight is current state, one at a time (D-103);
  - pricing and preview details, including delivery-flight costs and rates as code constants (D-104);
  - ATIS runway choice and the import check (D-105).
- Specs: milestone 5's schema (version 3) in `database.md`; design.md §3, §11 and §13.2; roadmap milestone 5.
- Plan: `docs/plans/2026-11-23-milestone-5-new-flight-and-plan.md` (8 tasks).

**Working / verified:**
- No code changed.

**Unverified or broken:**
- The unit of SimBrief's `cargo` parameter: Dave's 2-minute check before Task 4 (in the plan).
- Nothing is tested against Dave's SimBrief or SayIntentions accounts yet.

**Next step:**
- Dave reviews the plan and confirms D-103..D-105, then does the cargo-unit check. Then execute (executing-plans,
  D-033) from Task 1.

---

## 2026-11-23 — Milestone 4 verified by Dave

**Done:**
- Ran the real airport import into a scratch database first: 4,265 of 86,383 airports kept, 512 KB (results in
  `docs/notes/airport-data.md`).
- Dave confirmed D-094..D-098 and the seven older Proposed decisions (D-060, D-061, D-062, D-066, D-067, D-068,
  D-086). No decision is Proposed now.

**Working / verified:**
- Dave ran all five checks of the milestone 4 entry below, and they passed: the import into his own database (the
  Qt test's file set aside), his airline in the sidebar, N814SX awaiting delivery at KBFI on Fleet, $4.1M and two
  ledger lines on Money, no second charge after a reopen, a line-numbered notice for a broken `airline.yaml`, and the
  Money icon and minimum window size. Milestone 4's "done when" (roadmap) is met.

**Unverified or broken:**
- The deferred minors from milestone 4's review are still open (listed in the entry below). None blocks milestone 5.

**Next step:**
- Milestone 5 (New Flight and plan): write its plan, starting with where SimBrief's airframe weights are stored
  (`docs/notes/simbrief-airframes.md`) and belly cargo per flight (D-089).

## 2026-11-22 — PMDG variables from Dave's SPAD.neXt profiles (docs only)

**Done:**
- Extracted the PMDG data values and events from Dave's SPAD.neXt profiles for the 737 and the 777 into
  `docs/notes/pmdg-variables-from-spad.md`, with a target list for milestone 6's probe flight. The profiles
  themselves aren't committed.

**Working / verified:**
- No code changed. The meanings in the note are inferred from what each value lights on Dave's panels.

**Unverified or broken:**
- Every value still needs confirming in the probe flight. SPAD's addresses (`PMDGNG3:0000:018F`) have to be
  matched to field names in the PMDG SDK headers. The 777 profile reads almost nothing from the overhead.
- Dave's 777 profile still uses 737 commands for several Multi Panel buttons (ALT, APR, VNAV, FLCH, VS, CRS).

**Next step:**
- Unchanged: milestone 4's plan, starting with the schema in `docs/database.md`.

---

## 2026-11-22 — Milestone 4 built: the airline foundation (version 0.5.0)

**Done:**
- Plan `docs/plans/2026-11-22-milestone-4-airline-foundation.md`, all 9 tasks, executed inline (D-033):
  - **The airline database:** schema version 2 as in `docs/database.md`. The Qt test's file is set aside as
    `blocktime.test-schema.db`.
  - **Money and dates:** $5 rounding, the short and full forms, lease months.
  - **`blocktime-import.exe`:** OurAirports plus mwgg/Airports time zones, filtered (D-094).
  - **Config readers:** `catalog.yaml` and `airline.yaml` via yaml-cpp, with file-and-line errors (D-095).
  - **Leasing:** first months and monthly charges in date order, unpaid returns, drift warnings (D-096).
  - **`AirlineSession`**, the app's one entry point.
  - **Screens:** the Fleet table on real airplanes (D-097), a Money page, and the airline's name in the sidebar.
    The minute tick charges months that fall due while the app is open.
- Whole-milestone review by a fresh reviewer: 0 Critical, 4 Important, 8 Minor. All Important fixed, plus one Minor
  re-graded (D-098):
  - a busy timeout, and a checked BEGIN;
  - one bad airplane no longer stops the other leases;
  - a real airline is no longer mistaken for the Qt test's file;
  - the models reset only on change;
  - the "Can't afford" notice says how to retry.
- Docs: the README (set up your airline, airport data, screens, files), `CLAUDE.md`, `database.md` (built),
  `docs/notes/airport-data.md`, D-094..D-098.

**Working / verified (without the sim):**
- Release and debug builds have no warnings. **176 tests**: blocktime-tests 150 (one skipped timing check),
  blocktime-qt-tests 26. qmllint reports nothing.
- Dave's real `airline.yaml`, run against a scratch data folder with a one-airport fixture, leased N814SX (fin 1001,
  48 seats, holds 7,842 / 9,803 lb), posted $5,000,000 and -$900,000 (cash $4.1M), and wrote only the "started"
  line to errors.log. Private memory was 30 MB after startup.

**Unverified or broken:**
- **The real airport import ran on 2026-11-23** into a scratch database: 4,265 of 86,383 airports kept, 512 KB, about
  a second, and a second run updated in place. 33 large airports are left out, mostly ones missing from mwgg's zone
  file (YBSU, HSSK, and others; listed in `docs/notes/airport-data.md`). Dave's own `blocktime.db` hasn't been
  imported into yet: that's check 1.
- **The screens haven't been seen:** the layout, the Money icon (Segoe Fluent E8C7) and the minimum window size.
- **Deferred minors from the review:**
  - an airframe typo names catalog.yaml, not airline.yaml's line;
  - back-dated leases can leave cash negative;
  - leased airplanes aren't charged while a config file is invalid (caught up after);
  - no drift warning for starting_cash or founded_on;
  - ANSI paths in messages;
  - "UNPAVED" counts as paved;
  - a new airplane's id is re-read with a SELECT.
- D-094..D-098 were confirmed by Dave on 2026-11-23.

**Dave's checks (no sim needed; milestone 4 doesn't touch the recorder):**
1. Download the airport files and run the import (README, "Airport data"). Expected: "The Qt test's database was set aside as
   blocktime.test-schema.db.", then "Read 86383 airports, kept 4265" (the numbers drift a little as OurAirports
   updates daily). The old `blocktime.db` is now `blocktime.test-schema.db` next to the new one.
2. Start `build\x64-release\BlockTime.exe`. Expected:
   - **Sidebar:** "Soxxly Airlines" under BlockTime.
   - **Fleet:** N814SX, 737-800 BBJ2, 737-800 BBJ2 VIP, Executive, KBFI, 0 lb, a blue "Awaiting delivery" pill. No
     notices (the import already set the old file aside).
   - **Money:** $4.1M ($4,100,000), with "Lease N814SX, 22 Nov – 21 Dec -$900,000" above "Opening cash $5,000,000".
3. Close and reopen. Expected: the same cash and no second lease line.
4. Break `airline.yaml`'s indentation and reopen. Expected: the same Fleet and Money, plus a notice starting
   "airline.yaml line". Then fix it.
5. Check that the Money icon looks like money and that nothing clips at the smallest window size.

**Next step:**
- Dave's checks above (and the OK to download the airport files for the recorded counts). Then milestone 5 (New
  Flight and plan): its plan, starting with where SimBrief's airframe weights are stored
  (`docs/notes/simbrief-airframes.md`).

---

## 2026-11-22 — Milestone 4 planning: the schema draft (docs only)

**Done:**
- Settled with Dave:
  - times are ISO text in UTC (D-081);
  - the catalog is a template copied into the database at lease time, and the database is the source of truth
    (D-082);
  - lease affordability now, slots in milestone 6 (D-083);
  - airport time zones from an airport dataset joined on ICAO (D-084).
- Registration and SimBrief airframe are entered per airframe (D-087), so the matching check now compares aircraft
  type and origin, not registration (D-088, supersedes D-071).
- Belly cargo is chosen per free flight and per rotation; a configuration only says whether it can carry it, and
  the BBJ2 can't (D-089, built in milestone 5).
- Drafted `docs/database.md`: conventions, entity diagram, every milestone 4 table, the leasing and monthly-charge
  processes, and a sketch of milestones 5–6.
- Dave rejected the first draft's subtype tables as designing around the rules rather than their intent. The
  schema now has one `airframe` table, a `role` on the aircraft type, and lease charges pointing at their ledger
  lines (D-090, supersedes D-085). The rules' intent is now in `CLAUDE.md`.
- Leased planes are **airplanes**; an **airframe** is the catalog template they're made from (D-091). Specs and
  the schema are renamed; the code follows in milestone 4.
- Captured for after the MVP: managing airframes (the catalog) in the app, with the settings screen (D-092).
- A review pass simplified the schema further (D-093): no airline or runway tables, airports don't point at their
  import, types refresh from the catalog, and a lease's end is two columns on `airplane`. Dave approved the schema;
  the milestone 4 plan is next.
- Claude's calls, all Proposed: setting the test database aside with migrations from 2
  (D-086), the airport import filter and the identity exception (in D-084 and D-082).

**Working / verified:**
- No code changed.

**Unverified or broken:**
- Which SimVar tells the PMDG variants apart (`TITLE`, `ATC MODEL`, `ATC TYPE`…) for D-088: probe before
  milestone 6's matching check is built.
- The licence text of mwgg/Airports (MIT at the repo level) and OurAirports' terms. ourairports.com's certificate
  had expired when fetched.

- Config files written: `config/catalog.yaml`, `config/airline.example.yaml`, and Dave's own `airline.yaml` and
  `catalog.yaml` in `%LOCALAPPDATA%\BlockTime\` (Soxxly Airlines, XLY, SOCKS; BBJ2 N814SX, fin 1001, at KBFI).
  The BBJ2's SimBrief values are in `docs/notes/simbrief-airframes.md`.
- Wrote the milestone 4 plan: `docs/plans/2026-11-22-milestone-4-airline-foundation.md` (9 tasks).

**Next step:**
- Dave reviews the plan. Then execute it (executing-plans, D-033), starting with Task 1 (the database).

---

## 2026-11-22 — Design: the complete flight flow (docs only)

**Done:**
- Brainstormed the flight flow with Dave and wrote it into `design.md` as the new section 13 (old 13–16 are now
  14–17). It covers New Flight, planning, before departure, the matching check, stages and sub-events, the arrival
  gate, after the flight, and interrupted flights.
- Decisions D-069..D-076: milestones aim at the flight flow, SimBrief dispatch page with SayIntentions runways, the
  matching check, interrupted flights discarded (supersedes D-009), GSX events, arrival gates through SayIntentions,
  rotations unlocked by flying their legs, MVP setup from config files.
- `recorder.md`: crash handling now discards, new sections on the matching check, GSX and parking spots, and a note
  that milestones 4–7 are being replanned.

**Working / verified:**
- No code changed.

**Unverified or broken:**
- Probe flights still needed: GSX state values, PMDG switch readability, SayIntentions gate names.
- Dave reviewed and confirmed everything above, including D-071, D-074, D-075's details, the roadmap's calls,
  the database rules (D-078), the airport import (D-079) and $5 rounding (D-080).

- Agreed the thin-slice roadmap (D-077) and wrote `docs/roadmap.md` (milestones 4–10).
- Database design rules (D-078, `CLAUDE.md`), the one-time airport import (D-079), money lines rounded to the
  nearest $5 (D-080).

**Next step:**
- Dave requests a SayIntentions developer key and sends his SPAD.neXt profiles. Then milestone 4's plan
  (writing-plans), starting with the schema in `docs/database.md`.

---

## 2026-11-22 — One Qt app, merged to main (version 0.4.0)

**Done:**
- **Restructure (D-064..D-066):**
  - `recorder/` moved to the repo root with `git mv`, keeping history. The build is now
    `cmake --preset ...` from the root.
  - `webapp/` and the console recorder are removed (D-065).
  - The app is `BlockTime.exe`, version 0.4.0.
- **Missing tests (D-051):** `blocktime-qt-tests` covers the event feed, the bridge, and the Flights and Fleet
  models. Each test was checked by breaking the code on purpose.
- **Whole-branch code review**, by a fresh reviewer: no Critical findings, 2 Important, 13 Minor. Fixed:
  - **Important:** `LOST:` events and stderr errors now go to `errors.log` (D-067).
  - **Important:** the Flights list loads on a worker thread (D-068). A synthetic 30-day log took 4.8 s, which
    would have frozen the window.
  - **Minor:**
    - Qt messages have the CARTO key replaced by `<key>`.
    - A guard stops and joins the recorder even if `aboutToQuit` is skipped.
    - An odd file name in the log folder can't crash the app on a non-UTF-8 code page.
    - A defensive check in the history reader, a cross-thread test, and stale comments.
  - **Documented in D-061:** Fleet hours count only 30 days of log, and the test `blocktime.db` already on disk.
- **Docs:** the root README (build, test, run, map key, files), CLAUDE.md (one app, library split, Qt/QML
  conventions, repo map), `design.md`, `recorder.md` (milestone 8 dropped; airline milestones to plan), and the index.
- **Merged** `qt-ui-spike` into `main`. Not pushed.

**Working / verified (without the sim):**
- Release and debug build from the root with no warnings. **117/117 tests** (blocktime-tests 93, of which 1 is a
  skipped timing check; blocktime-qt-tests 24). qmllint reports nothing.
- `BlockTime.exe --demo` shows v0.4.0 and the real flights. `errors.log` gets its "started" line. On the synthetic
  30-day log, the page says "Loading flights..." and stays responsive, and 30 flights appear after about 5 s.

**Unverified or broken:**
- No sim flight with 0.4.0 yet. The recording code is unchanged, but the shutdown guard, the error log and the
  async list are new. On the next flight, expect the same results as Qt UI test 2's Part B, and `errors.log` holding
  only "started" lines.
- **Deferred minors from the review:**
  - #3: no hint when the key is wrong.
  - #9: `seedIfEmpty` ignores SQLite errors.
  - #12: tracks across the 180° meridian.
  - #15: the Fleet card title binding.
  - A held block event (D-049) refreshes the Flights list only at the next block event.
  - A long, high-latitude synthetic track (37°N → 67°N) didn't fit entirely in the map view.
- D-066..D-068 are Proposed.

**Next step:**
- Dave flies one leg with `build\x64-release\BlockTime.exe` (Part B checks), then milestone 4 (phases) with the
  sim-freeze rule (D-058). Later ideas: a map style picker, and an airframe page with all its legs on one map.

## 2026-11-22 — Decision: Qt wins (D-063)

**Done:**
- Dave chose one native Qt app (D-063). D-001, D-004 and D-007 are marked superseded.

**Next step:**
- Before the merge (D-051): settle the repo layout and the console recorder's future, add the missing tests, run a
  code review on the branch, then rework the docs (CLAUDE.md, `design.md`, `recorder.md`, milestones 4–8) and
  merge to `main`.

## 2026-11-22 — Qt UI test 2 flown: everything worked

**Done:**
- Dave ran Part A (the app in `--demo`) and Part B (one MSFS flight, KSAN → KSAN in the PMDG 737-800, N818SX)
  with the release `blocktime-app.exe`.

**Working / verified:**
- Part A (Dave): "everything works... surprisingly perfect". That covers the map's dragging, zooming and
  tiles, the flight list, and Fleet sorting.
- Part B (Dave): every step worked, including the new flight appearing at the top of Flights after block in
  without a restart, and Fleet's N818SX count going up.
- **Task Manager during the flight: memory peaked around 70 MB, CPU 0.3% at most and mostly 0%.** Both are inside
  the limits (100 MB, 1%).
- Log (`events-2026-11-23.jsonl`):
  - `block_out` 00:39:04Z (12,128 lb) and `block_in` 01:04:38Z (9,622 lb), 25:30 block, 2,506 lb used.
  - The Flights reader gives 63.0 nm and 8,020 ft highest. The 7 flights load in 50 ms.
  - The KSAN scenery freeze came back (50 s, about 6 min after block out) and was logged as
    `sim_unresponsive`/`sim_responsive`, with no effect on the flight.
  - Dave quit the sim (`sim_disconnected` `sim_quit`), then closed the app (`recorder_stopped`). No warnings.
- All of UI test 2's pass criteria are met (see `docs/qt-ui-test-context.md`).

**Ideas from Dave for later (not MVP):** a map style picker (e.g. a dark map with terrain), and clicking an airframe
in Fleet to see all its flights, every leg on one map. Details in the context doc.

**Next step:**
- Dave's Qt decision (D-050, `docs/qt-ui-test-context.md` "Deciding afterwards"). If Qt wins: tests and a code
  review on the branch, merge, and a decision superseding D-001 and D-004 (D-051).

## 2026-11-22 — Qt UI test 2 built (branch qt-ui-spike)

**Done:**
- Plan: `docs/plans/2026-11-22-qt-ui-test-2.md`, all 7 tasks. `main` was merged into the branch first (D-058).
- Side menu with three pages: **Live** (test 1's screen, unchanged), **Flights** and **Fleet** (D-062).
- **Flights:** the flights rebuilt from the event log (D-060), newest first, with block times, fuel used, distance
  and highest altitude, and the flown track on a dark **CARTO Dark Matter** map (D-059). The key is in
  `%LOCALAPPDATA%\BlockTime\settings.json`. The list reloads after every block event.
- **Fleet:** a sortable table from SQLite (`%LOCALAPPDATA%\BlockTime\blocktime.db`, test schema, 8 seeded airframes)
  with each tail's flights and block hours from the log (D-061). sqlite3 3.54.1 comes from vcpkg.
- Docs: D-059..D-062, the map probe results in `docs/notes/qt-setup.md`, the README's Qt section, and the context
  doc.

**Working / verified (without the sim):**
- Release and debug build with no warnings. **83/83 tests** (31 new: flight history, settings and tile cache,
  fleet store). qmllint reports nothing. The console recorder smoke run is unchanged.
- Dave's real log loads in 35–41 ms (6 flights, 2,220 track points). Every flight matches the log.
- Map: Dave's key shows the dark map with CARTO's credit line (debug and release). With no key, the track is drawn
  on the plain background with a note. A wrong key shows CARTO's "API KEY REQUIRED" tiles and the app keeps
  working. Ramp-only flights show at airport scale.
- Fleet: 8 rows; N818SX 2 flights / 0.8 h; every column sorts both ways; an unusable data folder shows SQLite's
  message instead of the table.
- **Release app in `--demo`** (10 s each, no sim). Task Manager's Memory column (private working set): **31 MB**
  on Live, **44–46 MB** after five flights on the map and the Fleet table. Working set 95 → 110 MB and private bytes
  100 → 117 MB, which also count shared Qt DLLs and committed memory. CPU 0–0.02% on every page.

**Unverified or broken:**
- Not seen in the sim: the list updating after a block in while the app is open, and memory/CPU during a flight
  with the map opened once.
- Dragging and zooming the map: not tested by script.
- Decisions D-060..D-062, and D-059's details, are Proposed (D-059's provider is Dave's choice).

**Sim checks for Dave** (one MSFS load; release `blocktime-app.exe`, not the console recorder):
1. Before loading the flight, open **Flights**. Expect today's flights on the dark map; select a few. Drag and
   scroll-zoom the map.
2. Open **Fleet**. Expect 8 rows. Note N818SX's flights and hours. Click a header twice to sort both ways.
3. Back on **Live**, fly a leg as usual. Now and then check Task Manager's Memory for `blocktime-app.exe`. Expect
   it under 100 MB (about 45 MB) and CPU under 1%.
4. After block in, open **Flights** without restarting. Expect the new flight at the top, selected, with its track
   matching the route flown.
5. Open **Fleet**. Expect N818SX's flights up by one and its hours up by the block time.
6. Your verdict on the map and the two data screens, and the Qt decision (`docs/qt-ui-test-context.md`, Deciding
   afterwards).

**Next step:**
- Dave's sim checks above, then the Qt decision. If Qt wins: tests and a code review on the branch, merge, and a
  decision superseding D-001 and D-004 (D-051).

## 2026-11-22 — Qt UI test 1 flown: passed

**Done:**
- Dave flew KSAN → KSAN in the PMDG 737-800 (N818SX) with the release `blocktime-app.exe` in place of the console
  recorder.

**Working / verified (in the sim):**
- Log (`events-2026-11-22.jsonl`, 21:02–21:55Z): `recorder_started`, `sim_connected`, `block_out` 21:28:23Z
  (15,316 lb), `block_in` 21:55:15Z (12,141 lb, 26 min 52 s), then `sim_disconnected` (`recorder_exit`) and
  `recorder_stopped` when the window closed. No warnings, no lost events.
- Dave's Task Manager readings during the flight: **CPU never above 0.2%, memory never above 30 MB.** Both are well
  inside the limits (1%, 100 MB). Task Manager's Memory column is the private working set, so it reads lower than
  the 87–92 MB working set / private bytes measured at idle without the sim; the two aren't the same number.
- Dave on the look: "beautiful and exactly what I was looking for."
- All four test 1 pass criteria are met (see `docs/qt-ui-test-context.md`).

**Unverified or broken:**
- Nothing new. The stderr-only errors from `EventLog` / `SimConnection` are still not shown in the app (accepted).

**Next step:**
- UI test 2 on `qt-ui-spike`: post-flight route map, fleet list from SQLite, side menu (D-051). Write its plan
  first. The Qt decision comes after test 2.

## 2026-11-22 — Qt UI test 1 built (branch qt-ui-spike)

**Done:**
- Plan: `docs/plans/2026-11-22-qt-ui-test-1.md`. All work is on the branch **`qt-ui-spike`** (Dave's name; D-051 said
  `spike/qt-ui`), built inside the recorder project so it can merge as it is if Qt wins (D-052).
- The recorder loop moved out of `main.cpp` into `Recorder` (library `blocktime-sim`, D-053). The console recorder
  is a thin front end and behaves as before.
- New `blocktime-app.exe` (Qt 6.12, Qt Quick, Basic style): it runs the recorder on its own thread and has a dark
  theme with four building blocks. The screen shows a header with the connection pill and Open log folder,
  aircraft, eight live tiles, a flight card with a running block clock, and an event feed (D-054).
- QML hot reload in debug builds (D-055), windeployqt after each build (D-056), and a `--demo` mode (D-057).
- Docs: D-052..D-057, `docs/notes/qt-setup.md`, the README's Qt section, and the status and findings in
  `docs/qt-ui-test-context.md`.

**Working / verified (without the sim):**
- Release and debug build with no warnings. 52/52 tests pass in both. qmllint reports nothing.
- Console recorder smoke run (lone `block_out`): same console lines and log lines as 0.3.0. A second copy exits
  with code 3.
- App, without the sim:
  - Closing the window writes `recorder_stopped` and the process is gone in about 0.2 s.
  - A left-open flight is closed as `recorder_crash`.
  - With the console recorder running, the app shows "Recorder already running" and writes nothing.
- Hot reload: a Theme colour change shows in about 1.5 s with no rebuild. A QML typo shows an error window and the
  app keeps running. The fix brings the window back, and closing still writes `recorder_stopped`.
- Release app at idle: about **87–92 MB** (working set and private bytes) and **0% CPU** over 10 s. That's close to
  the 100 MB limit before any sim connection.
- QML back-and-forth for the first full screen: 4 fixes, each found and fixed in one pass (listed in the context
  doc).

**Unverified or broken:**
- Nothing has been seen with the sim yet. The live values, the block events in the app and the in-flight
  memory/CPU are all unverified.
- The windowed app doesn't show the few errors `EventLog` / `SimConnection` print straight to stderr (accepted for
  now, see `docs/notes/qt-setup.md`).
- Decisions: Dave confirmed D-053..D-057 (Accepted).

**Dave's sim test (Qt UI test 1):** one MSFS load, PMDG 737 at a KOAK gate. Build the branch first
(`git switch qt-ui-spike`, then the usual release configure and build). Use
`recorder\build\x64-release\blocktime-app.exe`, and **don't** start the console recorder.
1. Start the app before MSFS. Expect the pill to go "Waiting for sim" → "Sim starting" → "Connected".
2. In the cockpit at the gate, expect the tiles to fill in: brake SET (amber), GROUND, fuel matching the FMC,
   engines 0 / 2, and the aircraft title and tail in the top card.
3. Push and taxi ≥ 10 m. Expect a BLOCK OUT line in the event feed, and the flight card to show the block out time
   with the clock running.
4. Fly the leg as normal. Now and then, check Task Manager → Details for `blocktime-app.exe`: Memory (expect under
   100 MB) and CPU (expect under 1%). Note the highest values you see.
5. Park and set the brake with the engines off. Expect BLOCK IN in the feed, and the flight card to show "Last
   flight: Block in H:MM · <fuel out> → <fuel in> lb".
6. Close the app window. Expect the newest lines in `events-*.jsonl` to be `sim_disconnected` (`recorder_exit`) and
   `recorder_stopped`.
7. Your verdict: does it look like FlyHub / Sim Toolkit Pro rather than an "Intro to Programming" app? What would
   you change first?

**Next step:**
- Dave reacts to the screenshots and flies the test above. Then UI test 2 (route map, fleet list from SQLite, side
  menu). If memory in flight goes over 100 MB, look at where Qt's baseline goes (the renderer, loaded QML modules)
  before test 2.

---

## 2026-11-22 — Recorder 0.3.0 sim test at KOAK

PMDG 737-800 at a KOAK gate, one MSFS load (Dave reloaded the flight once at the start). Log:
`events-2026-11-22.jsonl`, 19:15–19:51 UTC.

**Results (all pass):**
1. Push and taxi: `block_out` at the 19:35:25 release, `moved_m` 11.1, fuel 15,517 lb.
2. Escape menu (3 s) and active pause (5 s): no `sim_stopped`, no `flight_interrupted`.
3. Exit to the main menu: `sim_stopped` and `flight_interrupted` (`sim_stopped`) for that flight, about 1.3 s
   after the `full` pause flag.
4. Second flight: `block_out` at the 19:48:04 release, `moved_m` 10.4.
5. Second recorder: nothing in the log; the first kept recording.
6. Recorder killed and restarted: `recorder_started`, then `flight_interrupted` with flight
   `2026-11-22T19:48:04.035Z` and reason `recorder_crash`.
   - The brake had been set at 19:48:34, before the kill. So after the restart, the release at 19:50:16 and 11 m
     of taxi opened a new flight. This is the accepted D-048 gap; its wording now also covers a brake that is
     already set at the restart.
7. Exit to the main menu: `sim_stopped`, and the gap flight was interrupted (`sim_stopped`). That shows the gap
   flight is cleaned up the normal way. MSFS wasn't quit (the recorder was stopped with Ctrl+C), so `sim_quit`
   wasn't seen this time. That code didn't change since the 0.1.1 test, where it was seen.

**Noted for the first time:** the `Sim` state flaps on the way to the main menu (stopped, running, stopped within
about 3 s). Only the first stop interrupts. Details are in `docs/notes/msfs-observed-behaviour.md`.

**Decisions:** Dave confirmed D-047, D-048 and D-049 (Accepted) after this test.

**Next step:** milestone 4 (phases).

## 2026-11-22 — Planning: Qt UI test builds (docs only)

**Done:**
- Brainstormed the app stack with Dave. Decided to run two throwaway Qt 6 + QML test builds between milestones 3
  and 4 to decide whether BlockTime becomes one native app (D-050), on the branch `spike/qt-ui` (D-051, amends
  D-038).
- Wrote `docs/qt-ui-test-context.md`: how we got here, what Dave wants, what each build answers and how to decide.
  It also notes side topics from the same chat (recorder→app link ideas, GSX, Navigraph dropped).
- Added the test builds to the milestone list in `recorder.md` and the docs index.

**Working / verified:**
- No code changed.

**Unverified or broken:**
- Nothing new. Milestone 3's in-sim checks below are still in progress.

**Next step:**
- Dave finishes milestone 3's in-sim checks. Then Dave installs Qt 6 (official online installer, MSVC 64-bit kit)
  and we plan UI test 1 on `spike/qt-ui`.

---

## 2026-11-22 — Recorder milestone 3: flights always end (0.3.0)

**Done:**
- Plan: `docs/plans/2026-11-22-recorder-milestone-3.md`. 52 tests (19 new).
- **Main menu (D-047):** when the sim's `Sim` state changes to stopped with a flight open, `flight_interrupted`
  is logged with reason `sim_stopped`. This covers the main menu, restarting a flight and Escape → Quit.
- **Killed recorder (D-048):** at the next start, a flight left open in the log is closed with reason
  `recorder_crash`, and the console says so.
- **Failed writes (D-049):** a block event whose write fails is held, shown on the console, retried, and printed
  as `LOST:` at exit if it still couldn't be written.
- Code review: no Critical findings and one Important one. A sim kill logs `sim_stopped` about 5 s before the
  process is gone, so a killed MSFS now reports `sim_stopped` rather than `sim_process_gone`. The behaviour was
  kept and the docs corrected (D-047). The Minor doc slips were fixed too.

**Working / verified (without the sim):**
- Release and debug builds have no warnings, and 52/52 tests pass in both.
- Smoke run with a log folder holding a lone `block_out`: the first start logged `flight_interrupted`
  (`recorder_crash`) and printed the console line. The second start logged nothing new.

**Changed since 0.2.0:**
- Force-terminating MSFS during a flight now gives `flight_interrupted` with `sim_stopped`, not
  `sim_process_gone`. The 0.2.0 test's step 8 would read differently today.

**Decisions for Dave to confirm:** D-047, D-048 and D-049 are Proposed.

**Deferred review items:**
- A file in the log folder with a name outside the Windows code page could make the startup scan throw, so the
  recorder would fail at every start until the file is removed.
- Mixing an elevated ("Run as administrator") recorder with a normal one gets past the single-instance check. The
  second copy could then close the first one's flight as `recorder_crash`. This is pre-existing D-037 code.
- No test pins that a sim stop with no flight open also resets the brake baseline.

**Unverified (Dave to test in the sim with 0.3.0):** one MSFS load, two flights from the main menu. Use the PMDG 737
at a KOAK GSX gate. Start the recorder first.

*Flight 1: the main menu ends it.*
1. Push and taxi ≥ 10 m. Expect `block_out`.
2. Open and close the Escape menu, then turn active pause on and off. Expect no `sim_stopped` and no
   `flight_interrupted`.
3. Escape → exit to the main menu. Expect `sim_stopped`, then `flight_interrupted` with reason `sim_stopped`,
   within a few seconds.

*Flight 2: a killed recorder. Load the 737 at a KOAK gate again from the main menu.*

4. Push and taxi ≥ 10 m. Expect `block_out`.
5. Start a second recorder. Expect it to say it's already running and close. The first keeps recording, and there's
   no `flight_interrupted`.
6. In PowerShell, run `taskkill /F /IM blocktime-recorder.exe`, then start the recorder again. Expect:
   - the console line `Previous flight <id> was left open ...`
   - in the log, `recorder_started`, then `flight_interrupted` with that `flight_id` and reason `recorder_crash`
   - no new `block_out` while you keep taxiing. Don't stop and set the brake: that opens a new flight (the
     accepted D-048 gap).
7. Last: exit to the main menu, then quit MSFS. Expect `sim_stopped` with no `flight_interrupted` (no flight is
   open), then `sim_disconnected` (`sim_quit`).

**Next step:**
- Dave runs the checklist and confirms D-047 to D-049. Then milestone 4 (phases).

## 2026-11-22 — Recorder 0.2.0 sim test at KOAK

**Done:**
- Dave ran the 0.2.0 checklist in one MSFS load: a PMDG 737-800 pattern from a GSX gate, then the 777-300ER at a
  gate. Log: `events-2026-11-22.jsonl`, from line 450.
- New observations are in `docs/notes/msfs-observed-behaviour.md`.

**Working / verified in the sim:**
1. **Push:** exactly one `block_out`, timed at the push release (16:42:53.237). `fuel_lb` 15,761.7 matches the
   release sample, after GSX refuelling. It was confirmed 11 s later at 11.1 m. The set after the push and the
   release to taxi made no events.
2. **Hold short:** skipped (Dave forgot). Still covered by the unit tests.
3. **Taxiway stop after landing:** set and released with the engines running. No `block_in`.
4. **Gate:** `block_in` with `time` = the set (17:06:13.713), `shutdown_time` = the last engine off (17:06:15.671)
   and `block_time_s` 1400, which equals in − out. Fuel at the set and at shutdown are both right.
5. **777 loaded with the brake off:** no `block_out`, across two invalid stretches during the load.
6. **777 engines:** `eng_running` went `[false,true]` → `[true,true]` → `[true,false]` → `[false,false]`. No
   `block_in`, because it didn't fly.
7. **Ctrl+C:** `sim_disconnected` (`recorder_exit`), then `recorder_stopped`. The restart reconnected at once. The
   exit code itself wasn't captured, but the exit path ran to the end.
8. **777 push, then MSFS ended:** `block_out` (13.8 m), then `flight_interrupted` with `sim_process_gone`.
   Dave force-terminated MSFS rather than quitting from the main menu, so that is the correct reason. This also
   checks the crash path.

**Unverified or odd:**
- The hold-short set/release (step 2) hasn't been seen in the sim.

**Dave's answers to the milestone 2 open questions (D-046):**
- The recorder never resumes a flight. Exiting to the main menu means the flight is over, and an open one should
  be logged as interrupted. The web app discards or completes interrupted flights.
- Turnarounds happen in the sim: shut down, then either exit to the main menu or deboard, refuel, board, restart
  and fly the next flight. Flights are often chained. The parking brake stays set from block in until the next
  push, so a block-out candidate can't start early, and the "candidate never expires" review item doesn't need
  fixing.
- D-042, D-043 and D-045 are confirmed (Accepted). D-044 is replaced by D-046.

**Next step:**
- Milestone 3, re-scoped by D-046 (see `docs/recorder.md`): end an open flight at the main menu, close a flight
  left open by a recorder crash on the next start, and surface failed block-event writes.

## 2026-11-22 — Recorder milestone 2: block out / block in (0.2.0)

**Done:**
- Plan: `docs/plans/2026-11-22-recorder-milestone-2.md`.
- **Unit tests (D-041):** GoogleTest, a `blocktime-core` library, and `ctest --preset x64-release`. 33 tests.
- **Block detection:** `BlockDetector` implements block out (D-031) and block in (D-032), with the details in
  D-042 and D-045.
- **New events (D-043):** `block_out`, `block_in` and `flight_interrupted`.
- **Lost session (D-044):** an open flight is logged as `flight_interrupted` and forgotten. Resume comes in
  milestone 3.
- **Code review** (requesting/receiving-code-review), two findings fixed:
  - A single `on_ground=false` sample could lose the flight or leave it stuck open.
  - Brake state survived a trip to the main menu, so a flight loaded with the brake off counted as a release.

**Working / verified (without the sim):**
- Release and debug builds have no warnings, and 33/33 tests pass in both.
- With MSFS closed:
  - The exe starts and logs `recorder_started`.
  - A second copy exits with code 3.
  - `--help` works.
- Not checked: Ctrl+C exiting with code 0. It couldn't be signalled from Claude's shell; only one call was added to
  the exit path.

**Decisions for Dave to confirm:**
- D-042 (detection details), D-043 (event fields: fuel at the set **and** after shutdown), D-044 (lost session) and
  D-045 (flicker / invalid stretches) are Proposed.
- **Open question 1:** a flight that is open when you go to the main menu, or load another flight, without
  quitting MSFS. The recorder keeps it open, which has two effects:
  - The next flight's push is swallowed.
  - Its landing and shutdown close the old `flight_id`, with the old block-out time and fuel. If the old flight
    had taken off, a brake set at the new gate with the engines off even gives an immediate `block_in`.
  - Options: treat "back to the main menu" as `flight_interrupted`, or interrupt only when the position jumps
    when the next flight loads. How often do you leave a flight open like that?
- **Open question 2:** at the gate, do you ever release the brake after shutdown (chocks in) and then push the
  next flight without setting it again? If so, block out would be timed at that early release, with fuel from
  before refuelling.
- A return to the gate without taking off leaves the flight open, with the same effect as question 1.

**Unverified (Dave to test in the sim with 0.2.0):** one MSFS load covers everything. Quitting MSFS is the
last step. Start the recorder first, then fly a KOAK pattern in the PMDG 737 from a GSX gate.

*PMDG 737, KOAK pattern:*
1. **At the gate:** startup profile set and release, then GSX set, release for the push, set after the push, and
   release to taxi.
   - Expect exactly **one** `block_out`, timed at the push release.
   - Its `fuel_lb` should equal the fuel at that moment.
   - The console prints `BLOCK OUT`.
2. **Hold short:** set and release the brake before takeoff. Expect no new events.
3. **After landing:** set and release at a taxiway stop. Expect no `block_in`.
4. **At the gate:** set the brake, then shut down both engines. Expect one `block_in`:
   - `time` = the moment of the brake set
   - `shutdown_time` = when the last engine stopped
   - `block_time_s` = block in − block out
   - The console prints `BLOCK IN`.

*Main menu, then the PMDG 777 at a KOAK gate (no sim restart):*

5. Load the 777 at a gate with the parking brake **off** at load. Expect no `block_out`: a brake that is already
   off at load isn't a release.
6. Set the brake, start the engines, then shut them down with the brake still set. Expect `eng_running` to go all
   false. This hasn't been seen on the 777 before. There's no `block_in`, because this flight didn't take off.

*Recorder restart (MSFS keeps running):*

7. Press Ctrl+C in the recorder window. Expect `sim_disconnected` (`recorder_exit`), then `recorder_stopped`, and
   no error. Start the recorder again; it reconnects.

*Last, because it ends the sim session:*

8. On the 777, release the brake and taxi at least 10 m. Expect `block_out`. Then quit MSFS. Expect
   `sim_disconnected` (`sim_quit`), then `flight_interrupted` with `sim_quit`.

**Deferred review items:**
- A failed write of a block event is only reported on stderr (the 0.1.2 deferred item; it matters more now).
- A block-out candidate never expires (see open question 2).

**Next step:**
- Dave runs the sim checklist and answers the open questions. Then milestone 3 (durable log and resume of an open
  flight), which is also where open question 1 is settled.

## 2026-11-22 — Planning: flight analysis milestone

**Done:**
- Added recorder milestone 7, **procedure capture**, to `docs/recorder.md`. Delivery to the app is now
  milestone 8.
- Added the end-of-flight analysis by Claude (0–100 score) to `docs/design.md` section 13 (D-040).
- Limited aircraft support to the PMDG 737 and 777 on MSFS 2020 (D-039).

**Next step:**
- Milestone 2 (block out / block in) is still next. Brainstorm what to capture at the start of milestone 7.

## 2026-11-22 — Second sim test (recorder 0.1.1)

**Sim test (PMDG 737-800, then PMDG 777-300ER, KSAN gate 32):** the details are in
`docs/notes/msfs-observed-behaviour.md`.

**Working / verified in the sim:**
1. Recorder started before MSFS: no `sim_disconnected` while MSFS started. One `sim_connected` with
   `process_watch: true`.
2. `aircraft_loaded` logged once per aircraft, with no empty paths and no duplicate telemetry. The 737 fuel was
   restored to 9,001 lb shortly after Ready to Fly.
3. Pause flags captured: `8` for the Escape menu, `4` for active pause, `1` for the menu and loading screens.
4. Loading screens: `sim_unresponsive` / `sim_responsive` only. Long stays at the main menu were quiet.
5. 737 engines: `eng_running` and `fuel_flow_pph` followed start and shutdown. `engines` = 2.
6. Quitting MSFS logged `sim_disconnected` with `sim_quit`.
8. The 777's fuel reads correctly.

**Open issues (debugging):**
- **A. A flight reload isn't logged: won't fix (D-034).** The 777 was loaded, PMDG failed, and Dave reloaded with
  Escape → Reload around 07:00:45. Only a `sim_stopped`/`sim_running` pair shows the reload, because
  `logAircraft()` skips a path equal to the last one logged (D-029). Dave only reloads at the gate, when PMDG fails
  to load, so this is accepted.
- **B. 777 parking brake: not a bug.** Dave set it once and never released it, which matches the log (set at
  07:02:17).

**Not tested:** 7 (ending `FlightSimulator.exe` mid-flight) and engine shutdown on the 777. Default aircraft no
longer need testing (D-039).

**Done after the test (recorder 0.1.2):**
- `paused` now has `kinds` with the `Pause_EX1` bits named (`full`, `active`, `sim`, ...), alongside the raw
  `flags` (D-035, Proposed). Release and debug build with no warnings. The new field hasn't been seen in the sim
  yet: on the next run, Escape should log `"kinds":["sim"]` and active pause `"kinds":["active"]`.
- **Code review fixes:**
  - A torn last line in the log is repaired when the log is opened (D-036).
  - Only one recorder can run at a time (D-037).
  - Messages that already arrived are processed before a sim crash ends the session.
  - The vcpkg version now matches (0.1.2).
- **Review items left for later:**
  - Logoff and shutdown don't write `recorder_stopped`: console handlers don't get those events once `user32` is
    loaded. The tray app will fix this.
  - Non-ANSI log paths make `path::string()` throw.
  - An event that fails to write is only reported on stderr, not queued and retried.
  - The `FlightSimulator.exe`-not-found warning isn't logged if the handshake times out.
  - There's no delay before reconnecting after a lost session.
  - The README doesn't list a few minor fields (`skipped_invalid`, the exception `send_id`/`index`).

**Next step:**
- Milestone 1 is merged to `main` (no pull request, D-038). Next is milestone 2 (block out / block in, D-031,
  D-032), with a written plan and TDD (D-033).
- D-035, D-036 and D-037 were approved by Dave.

## 2026-11-22 — First sim test; milestone 1 fixes (recorder 0.1.1)

**Sim test results (PMDG 737-800, KSAN gate 32, recorder 0.1.0):**
- Works: PMDG parking brake and fuel weight read correctly. The junk filter caught the main menu (0/0). A parked
  aircraft stays quiet. Pause is detected for both the Escape menu and active pause.
- Found: false `no_response` disconnects while MSFS was starting and on loading screens. There was an unexplained
  `UNRECOGNIZED_ID`. `aircraft_loaded` came with empty or duplicate paths. Telemetry lines were duplicated. The
  pause type wasn't recorded. The README run step assumed the wrong folder.
- Learned: details are in `docs/notes/msfs-observed-behaviour.md`, mainly that PMDG restores its saved fuel about
  60 s after load, and that 737 AGL reads about 8 ft on the ground.

**Done:**
- **Connection (D-028):**
  - The recorder waits for SimConnect's OPEN reply before counting a session as connected.
  - A sim crash is detected by watching the `FlightSimulator.exe` process.
  - Silence now only logs `sim_unresponsive` / `sim_responsive`.
  - `sim_disconnected` is only logged after a `sim_connected`.
- **Exceptions:** each `simconnect_exception` now names the failing call (`call`). An `UNRECOGNIZED_ID` from an
  early snapshot request is logged as ignored.
- **Less noise (D-029):** `aircraft_loaded` is deduplicated, and identical telemetry samples are skipped.
- **Pause (D-030):** pause now uses `Pause_EX1`, with the raw `flags` logged.
- **Engine data:** telemetry now has `engines`, `eng_running` per engine and `fuel_flow_pph`. These are needed for
  the block-in rule.
- **Block rules recorded (D-031, D-032):** Dave decided both; they will be implemented in milestone 2.
  - Block out = the brake release that leads to 10 m or more of movement, timed at the release.
  - Block in = a brake set after landing that stays set until engine shutdown.
- **Docs:** the README run step was fixed, the new events were documented, and the version went to 0.1.1.

**Working / verified (without the sim):**
- Release and debug builds have no warnings at /W4.
- With MSFS closed, Ctrl+C exits with code 0, and no `sim_disconnected` is logged.

**Unverified (Dave to test in the sim with 0.1.1):**
1. Start the recorder **before** MSFS. There should be no `sim_disconnected` lines while MSFS starts. Then one
   `sim_connected` with `"process_watch": true`.
2. Load the PMDG 737 at a gate. Expect:
   - `aircraft_loaded` logged once, with no empty path, and no duplicate telemetry lines.
   - About 60 s after load, `fuel_lb` should be about **9,000** if PMDG remembers the last FMC fuel.
3. Pause with Escape, then with active pause. Note the `flags` value logged for each.
4. Go back to the main menu, load another flight, and wait on the loading screen. You may see `sim_unresponsive` /
   `sim_responsive`, but **no** `sim_disconnected`.
5. Start the engines, then shut them down. `eng_running` should go `[true,true]` and back to `[false,false]`,
   `fuel_flow_pph` should rise and fall, and `engines` should be 2.
6. Quit MSFS normally. It should log `sim_disconnected` with `sim_quit`.
7. Optional: end `FlightSimulator.exe` in Task Manager during a flight. It should log `sim_disconnected` with
   `sim_process_gone` within a second or two.
8. Still pending from the first checklist: fuel and parking brake on a default aircraft and the PMDG 777.

**Next step:**
- Review the 0.1.1 log, name the `Pause_EX1` bits, commit milestone 1, then start milestone 2 (block out / block in
  per D-031 and D-032).

## 2026-11-21 — Recorder milestone 1: connect and read

**Done:**
- `/recorder` now builds: a CMake + presets + vcpkg (nlohmann-json) C++20 console app, `blocktime-recorder.exe`.
- Connects to MSFS with SimConnect (statically linked), retries with back-off, and detects a lost connection
  (QUIT / errors / heartbeat silence).
- Reads parking brake, on ground, fuel (lb + gal), lat/lon, MSL/AGL/indicated altitude, VS, GS, IAS, title and
  ATC ID once a second, only when values change. Junk samples are filtered out.
- Logs everything to daily JSONL files in `%LOCALAPPDATA%\BlockTime\events`.
- Compared the plan against Little Navmap's SimConnect code and adjusted it. Notes are in `docs/notes/`.
- Decisions D-019 to D-027 added; all approved by Dave.
- CLAUDE.md now says VS "2022 or newer", and `/app` was renamed to `/webapp` to match the real folder.

**Working / verified (without the sim):**
- Release and debug builds compile with no warnings at /W4.
- With MSFS closed it logs `recorder_started`, waits, and Ctrl+C exits with code 0 after logging `recorder_stopped`.
- `--help` works, and an unknown argument exits with code 2.

**Unverified (Dave to test in the sim):**
1. Start the recorder, then MSFS. It should log `sim_connected` within ~10 s of MSFS starting, and **no**
   `telemetry` lines at the main menu (at most `telemetry_invalid`).
2. Load a flight at a gate. It should log `sim_running`, `aircraft_loaded`, then `telemetry` with the right title,
   ATC ID, lat/lon, `on_ground: true` and the parking brake state.
3. Toggle the parking brake. A telemetry line should appear within ~1 s with the new `parking_brake`.
4. Compare `fuel_lb` / `fuel_gal` with the EFB or SimBrief load. Test the default aircraft **and** the PMDG
   737/777, and repeat the parking brake check on PMDG.
5. Pause and unpause. It should log `paused` and `unpaused`.
6. Go back to the main menu, then quit MSFS. It should log `sim_stopped`, then `sim_disconnected` (reason
   `sim_quit`), and go back to waiting.
7. Check that the junk filter isn't too strict or too loose during loading. Bring the JSONL file back so the
   thresholds can be tuned.
- Also unverified: whether the "Pause" event fires as expected in MSFS 2020; whether a sim crash is detected by the
  30 s silence timeout; and whether a parked aircraft really stays quiet with the CHANGED thresholds.

**Next step:**
- Review the JSONL from the in-sim test, then start milestone 2 (block out / block in events with time, position
  and fuel).

## 2026-11-21 — Design complete, repo created

**Done:**
- Product design worked out with Dave on a whiteboard and written up in `docs/design.md`.
- Recorder spec written in `docs/recorder.md`.
- Initial decisions recorded in `docs/decisions.md` (D-001 onward).

**Working / verified:**
- Nothing built yet.

**Next step:**
- Recorder milestone 1: create `/recorder` with a CMake + vcpkg C++ project, locate the MSFS 2020 SimConnect SDK,
  connect to the sim, read a few SimVars (parking brake, on-ground, fuel weight, position), and log them.
  Write `/recorder/README.md` with build and run steps.
