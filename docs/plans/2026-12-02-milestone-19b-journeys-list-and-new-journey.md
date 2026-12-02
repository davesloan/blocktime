# Milestone 19b — The Journeys List, New Journey and Edit Legs Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** the Journeys screen as a list of journey cards (name, start badge, layout, leg bar, progress, where it
stands, a mini map of the loop and a status pill), the New Journey form that creates one, and the same form in an
Edit legs mode that changes a journey's unflown legs, with the core that checks, previews and saves both.

**Architecture:** a new plain-C++ unit, `journey_draft.h`, checks a draft journey against the database and the
catalog (rules, per-leg distance, flight numbers, warnings, refusals) and is the one check behind the form's preview,
`createJourney` and the new `updateJourney`. `JourneyListModel` grows from a count into the list; a new
`NewJourneyModel` drives the form. QML only displays. No migration: 19a's tables hold everything.

**Tech Stack:** C++20 (MSVC), SQLite through the sqlite3 C API, GoogleTest, Qt 6 / QML (Basic style).

**Spec:** `docs/journeys.md` ("Flight numbers", "Editing", "Screens"), D-307, D-308, D-309, D-310 and D-311 in
`docs/decisions.md`, and the mockup `docs/mockups/m19-journeys.html` (v4: screen 1, the list; screen 3, New Journey).

## Findings and Dave's answers

- **Start, Resume, Pause, Delete and Edit legs wait for 19c** (Dave, 2026-12-02, D-311). The design puts them on a
  journey's page; 19b adds no buttons for them to the cards. So in 19b a journey can be created and listed but not
  started or flown, and Edit legs (core and the form's edit mode, built here) has no button until 19c's page adds one.
  The cards aren't clickable in 19b.
- **From 19a's progress entry, for this plan:**
  - A leg into a runway too short for the layout stays a **warning** (D-307). It can't leave a journey stuck once 19c
    gives Pause and Edit legs a button: pause, edit the leg. Nothing to build here beyond the warning.
  - **Journey names are compared ignoring case** (Claude's call, D-312): "around the world" is refused next to "Around
    the World". In code (`COLLATE NOCASE` in the check), not a migration.
  - **A diversion on a connecting leg** gets its test (Task 2).
- **Numbering when editing** (Claude's call, D-312). The design says "renumbers the unflown legs from the last flown
  leg's number". A journey started mid-loop has its flown legs in the middle (legs 4–6 of 9), so "last" means in
  flying order: the locked legs (flown, plus a planned one) are one run in loop order (D-309: legs are flown in loop
  order), and the unlocked legs are numbered in loop order from the leg after that run, wrapping past the last leg to
  leg 1, each above the one before, the first above the run's last number. Leg numbers then rise in the order Dave
  flies them, not always by leg number. With nothing locked, the whole journey is numbered from the starting number as
  `createJourney` does.
- **What Edit legs can change** (Claude's call, D-312): with nothing locked (no leg flown or planned), everything but a
  ship on it (name, layout, start, starting number, skipped digits, legs); once a leg is locked, the name and the
  unlocked legs only. While a ship is on a journey with nothing flown yet, the layout stays (it's the ship's) and the
  ship's airport must still start a leg that isn't connecting.
- **The mini map** is the loop drawn as lines on the card's dark thumbnail, with no map tiles (Claude's call, D-312;
  the mockup draws it the same way). Flown legs solid in the state's colour, the rest dotted grey.

## Global Constraints

- A journey: **at least 4 legs**, **at least 2,000 nm** (sum of great-circle legs), the last leg **ends at the start**,
  leg 1 **not connecting**; one layout; airports may repeat (D-307).
- Flight numbers: generated, never typed; **100–9999**; odd for an initial true course of **000–179.999°**, even for
  **180–359.999°**; never ending in a skipped digit; each above the one before; unique across journey legs, ships'
  free-flight numbers and planned flights' numbers (D-307). Flown and planned legs keep their numbers.
- Warnings, never blocks: a leg **longer than the type's `max_range_nm`** ("2,840 nm, past the layout's range"), and a
  leg into an airport whose **longest runway is under the layout's SimBrief profile's `min_runway_ft`** (no warning
  when the layout has no profile).
- History is facts (D-078): editing never touches `flight`, `journey_leg_flight` rows or a flown or planned leg's row
  beyond its `seq`. A flown leg is never deleted by Edit legs.
- `updateJourney` writes in one transaction.
- List order: flying, paused, planned, complete, then by name (D-308; `listJourneys` already does it).
- Pill texts: `Flying · Ship 4`, `Paused at KBOI`, `Planned`, `Complete · ready for rotation` (drawn in capitals).
  Colours: flying `Theme.journey`, complete `Theme.rotation`, paused `Theme.warn`, planned `Theme.textSecondary`.
- QML only displays: every text, rule line and refusal comes from C++ with a test. `pragma ComponentBehavior: Bound`,
  `required` properties, the GPL header and `import BlockTime` in every QML file; no continuous animation.
- No warnings at `/W4 /permissive- /utf-8`; `x64-debug` and `x64-release` build and pass `ctest`; qmllint reports
  only ReplayBar's old info line. Dave runs the release build.
- Version **0.27.0** (`project(blocktime VERSION 0.27.0 …)` in `CMakeLists.txt`).

## Review Focus

1. **Editing a journey started mid-loop** (legs 4–6 of 9 flown, leg 7 next): the unflown legs are renumbered from
   leg 6's number in flying order (7, 8, 9, then 1, 2, 3), the flown legs keep theirs, and no `UNIQUE` error comes
   from the swap. Test in Task 2 (`JourneyEdit.MidLoopRenumbersInFlyingOrder`).
2. **A flown leg's airports pulled out from under it**: the leg before a locked leg is changed to end elsewhere.
   Refused with "Leg 5 was flown from BIKF, so leg 4 must end there.", nothing written. Test in Task 2
   (`JourneyEdit.LockedLegKeepsItsOrigin`), and the form shows it as a ✕ line (Task 5).
3. **Half-typed codes in the form** ("KB", lower case, an unknown ICAO): the row says "not in the airport data", its
   distance and number are blank, numbers stop at the first unknown leg, and nothing throws. Test in Task 1
   (`JourneyDraft.UnknownAirportStopsNumbers`) and Task 5 (`NewJourneyModel.TypedCodesUpperCasedAndTrimmed`).
4. **A loop across the antimeridian** (a world loop through PANC and RJTT): the mini map unwraps longitudes leg by
   leg, so a Pacific leg isn't drawn across the whole thumbnail. Test in Task 3
   (`JourneyListModel.MapUnwrapsAntimeridian`).
5. **The edited journey's own numbers counted as clashes**: renumbering an unlocked leg onto a number it already had
   must not be refused as "already Around the World's leg 3". Test in Task 1 (`JourneyDraft.EditIgnoresOwnUnlockedNumbers`).

---

### Task 1: Checking a draft journey (core)

**Files:**
- Create: `src/journey_draft.h`, `src/journey_draft.cpp`, `tests/journey_draft_test.cpp`
- Modify: `src/journey_store.cpp` (`createJourney` uses `checkDraft`; the name check ignores case),
  `tests/journey_store_test.cpp`, `tests/test_airline.h` (`addJourneyAirports` gains LFPG, OMDB, PANC, RJTT and a
  short-runway field, e.g. `('KXSR', 'Short Strip', …, 4000)`), `CMakeLists.txt`

**Interfaces:**
- Consumes: `checkJourney`, `assignFlightNumbers`, `oddCourse`, `PlannedLeg`, `SkippedDigits` (`journey_rules.h`);
  `initialCourseDeg` (`geo.h`); `Catalog`, `CatalogType::maxRangeNm` (`catalog.h`); `loadJourney`, `JourneyView`
  (`journey_store.h`).
- Produces (`journey_draft.h`):
  ```cpp
  struct JourneyDraft {
      std::optional<std::int64_t> journeyId;  // set when editing
      std::string name, layoutName, startIcao;
      int firstFlightNumber = 0;
      SkippedDigits skip;
      struct Leg {
          std::string destinationIcao;
          bool connecting = false;
          std::optional<std::int64_t> legId;  // an existing journey_leg (editing)
      };
      std::vector<Leg> legs;
  };
  struct DraftLeg {
      std::string originIcao, destinationIcao, destinationName;  // name "" when unknown
      bool known = false;     // the destination is in the airport data (and so is the origin)
      double distanceNm = 0;  // 0 when not known
      std::string flightNumber;  // "" until it can be given
      bool locked = false;       // flown or planned (editing)
      std::string warning;       // "" or the range / runway / unknown-airport text
  };
  struct DraftCheck {
      std::vector<DraftLeg> legs;
      JourneyCheck rules;                 // over the legs as typed
      std::vector<std::string> refusals;  // name, numbers, locked legs; in that order
      bool ok() const;                    // rules.ok() && refusals.empty() && every leg known
  };
  // catalog may be nullptr (no warnings). Reads only; never writes.
  DraftCheck checkDraft(db::Database& db, const Catalog* catalog, const JourneyDraft& draft);
  ```

- [ ] **Step 1: Write the failing tests** in `journey_draft_test.cpp` (test airline with `addJourneyAirports` and a
  737-800 Premium profile with `min_runway_ft` 6,500):
  - `JourneyDraft.MockupPartway`: start KBOS, legs CYYR, BIKF (connecting), EIDW (connecting), LFPG, OMDB, first
    1200, no skips → 5 legs; `legs[1].originIcao == "CYYR"`; `rules.enoughLegs`, `rules.farEnough`, not
    `rules.closesLoop`; `legs[4].warning == "2,8xx nm, past the layout's range"` (assert it ends with
    `"nm, past the layout's range"`); every leg has a number; not `ok()`.
  - `JourneyDraft.ShortRunwayWarns`: a leg into KXSR → `warning == "Longest runway 4,000 ft, under the layout's
    6,500"`; a layout with no profile → no warning.
  - `JourneyDraft.UnknownAirportStopsNumbers`: legs CYYR, ZZZZ, EIDW → `legs[1].known` false, `warning == "Not in the
    airport data"`, `legs[1].distanceNm == 0`; `legs[0].flightNumber` set; `legs[1]` and `legs[2]` numbers `""`.
  - `JourneyDraft.NameRefusals`: `""` → `"Give the journey a name."`; an existing "Demo North Atlantic" typed as
    `"demo north atlantic"` → `"There's already a journey called Demo North Atlantic."`; editing that journey itself
    under its own name → no refusal.
  - `JourneyDraft.NumberClashRefused`: a ship whose free-flight number is 1201 → refusal `"Leg 1's flight number 1201
    is Ship N's flight number."` (the text `createJourney` has today).
  - `JourneyDraft.EditIgnoresOwnUnlockedNumbers`: a planned 6-leg journey edited with the same legs → no refusals,
    the same numbers.
  - `JourneyDraft.EditNumbersFromLockedRun`: a 6-leg journey with legs 1–2 flown (use the settle helpers from
    `journey_settle_test.cpp`) and leg 3 changed → legs 1–2 keep their numbers and `locked`; legs 3–6 numbered above
    leg 2's by `assignFlightNumbers`' rule.
  - In `journey_store_test.cpp`: `JourneyStore.NameTakenIgnoringCase` (`createJourney` refuses the lower-cased name).
- [ ] **Step 2: Run** `ctest --preset x64-debug -R "JourneyDraft|JourneyStore"` → the new tests fail (not built).
- [ ] **Step 3: Implement** `checkDraft` and point `createJourney` at it (`checkDraft(db, nullptr, draft)`; the first
  refusal, or the first failed rule in today's order and wording, becomes `*error`). Numbering with a locked run: find
  the run's last leg in loop order, list the unlocked legs from the one after it, wrapping; call
  `assignFlightNumbers` with that run's last course prepended, `from = 1`, `after` = its number. Number clashes skip
  this journey's own unlocked legs and its own planned leg. The range is `catalog->type(airframe->typeCode)->maxRangeNm`;
  the runway is `simbrief_profile.min_runway_ft` of the layout against `airport.longest_runway_ft`.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "Journey drafts: one check for the form, creating and editing (D-307, D-312)".

### Task 2: Edit legs (core)

**Files:**
- Modify: `src/journey_store.h`, `src/journey_store.cpp`, `src/airline_session.h`, `src/airline_session.cpp`
- Create: `tests/journey_edit_test.cpp`
- Modify: `tests/journey_settle_test.cpp`, `CMakeLists.txt`

**Interfaces:**
- Consumes: `JourneyDraft`, `checkDraft` (Task 1).
- Produces:
  ```cpp
  // journey_store.h. Rewrites the journey from the draft in one transaction: the journey row and skipped digits,
  // locked legs re-sequenced, unlocked legs deleted and inserted with their new numbers. Refused (nothing written)
  // when checkDraft refuses or the draft drops, reorders or changes a locked leg, changes what's fixed once a leg is
  // locked (layout, start, starting number, skipped digits), or a ship on it with nothing flown would have no leg to
  // start. `airlineIcao` goes in front of a planned leg's number in refusals.
  bool updateJourney(db::Database& db, std::int64_t journeyId, const JourneyDraft& draft, std::string* error,
                     std::string_view airlineIcao = "");
  // AirlineSession: create and edit with the session's catalog and airline code.
  std::optional<std::int64_t> createJourney(const JourneyDraft& draft, std::string* error);
  bool updateJourney(std::int64_t journeyId, const JourneyDraft& draft, std::string* error);
  ```

- [ ] **Step 1: Write the failing tests** in `journey_edit_test.cpp`:
  - `JourneyEdit.PlannedChangesEverything`: a planned journey renamed, its layout, start, starting number and legs
    changed → `loadJourney` shows the new ones, renumbered from the new starting number.
  - `JourneyEdit.MidLoopRenumbersInFlyingOrder`: 9 legs, started at leg 4's origin, legs 4–6 flown; leg 8's
    destination changed → legs 4–6 keep their numbers; legs 7, 8, 9, 1, 2, 3 have strictly rising numbers, the first
    above leg 6's; the three `journey_leg_flight` rows and their `flight` rows unchanged (compare before and after).
  - `JourneyEdit.AddAndRemoveShiftsLockedSeq`: legs 1–2 flown, a leg inserted after leg 3 and leg 5 removed → the
    flown legs keep their `journey_leg_id` and links; `seq` runs 1..n with no gaps.
  - `JourneyEdit.LockedLegKeepsItsOrigin`: legs 4–5 flown, leg 3's destination changed → refused `"Leg 4 was flown
    from <ICAO>, so leg 3 must end there."`; nothing changed.
  - `JourneyEdit.PlannedLegLocked`: the next leg planned (a `planned_flight_journey_leg` row) and dropped from the
    draft → refused `"Leg 3 is planned (XLY 1205); it can't change."`.
  - `JourneyEdit.FixedOnceLocked`: one leg flown, the starting number changed → refused `"The starting number can't
    change once a leg is flown."`; the same for layout and start (`"The layout …"`, `"The start …"`).
  - `JourneyEdit.ShipNeedsALegToStart`: started, nothing flown, ship at KBOS; the draft leaves no non-connecting leg
    from KBOS → refused `"Ship N is at KBOS: keep a leg from KBOS that isn't connecting."`.
  - `JourneyEdit.RulesStillApply`: an edit to 3 legs → refused `"A journey needs at least 4 legs."`.
  - In `journey_settle_test.cpp`: `JourneySettle.DiversionOnConnectingLegPauses`: a chain's second leg diverts →
    nothing linked for it, the journey paused, its next leg that connecting leg, the ship released at the diversion
    airport (19a's progress entry asked for it).
- [ ] **Step 2: Run** `ctest --preset x64-debug -R "JourneyEdit|JourneySettle"` → the new tests fail.
- [ ] **Step 3: Implement** `updateJourney`: in the transaction, delete the journey's unlocked legs, move the locked
  legs' `seq` out of the way (`seq + 10000`), then write the final `seq`s and insert the unlocked legs; update the
  journey row and replace its `journey_skipped_digit` rows only when nothing is locked. Then the two
  `AirlineSession` calls (passing `&catalog()` and `airlineIcao()`).
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "Edit legs in the core: locked legs stay, the rest renumbered in flying order (D-307, D-312)".

### Task 3: The list model

**Files:**
- Modify: `src/journey_list_model.h`, `src/journey_list_model.cpp`, `src/journey_store.h`, `src/journey_store.cpp`
  (`JourneyLegView` gains coordinates; `JourneyView` gains the start's city), `tests/qt_models_test.cpp`

**Interfaces:**
- Consumes: `JourneyView`, `JourneyLegView`, `listJourneys`; a complete journey's block time as a map
  `journeyId → block minutes` built in `app_main.cpp` from `AirlineSession::journeyMeasurements` (the model stays
  free of the database).
- Produces:
  - `JourneyLegView`: `double originLat, originLon, destLat, destLon`. `JourneyView`: `std::string startCity` (the
    airport's city, or its name with no city, D-181).
  - `JourneyListModel(std::vector<JourneyView>, std::map<std::int64_t, int> blockMinutes, QObject* parent = nullptr)`,
    `reset(...)` with the same two arguments. `count` and `emptyText` (now `"No journeys yet."` or `""`) stay.
  - Roles: `journeyId` (qint64), `name`, `startIcao`, `startCity`, `layoutName`, `journeyState` (`"flying"`, `"paused"`,
    `"planned"`, `"complete"`), `pillText`, `progressText` (bold part) and `distanceText` (the rest), `whereText`,
    `legBar` (list of `{share, state: "flown"|"next"|"todo", joinsPrevious}`), `mapLegs` (list of
    `{x1, y1, x2, y2, flown}` in a 640 × 260 box).

- [ ] **Step 1: Write the failing tests** (`qt_models_test.cpp`, test airline with `addJourneyAirports` and the demo
  seed or hand-made journeys):
  - `JourneyListModel.FlyingCard`: the demo's flying journey → `pillText == "Flying · Ship N"`, `progressText ==
    "2 of 6 legs"`, `distanceText == " · X of Y nm"` (formatted with thousands separators), `whereText == "At BIKF
    Keflavik · next BIKF → EIDW"`.
  - `JourneyListModel.PausedCard`: → `pillText == "Paused at KBOI"`-style (the next leg's origin), `whereText == "Any
    737-800 Premium at <ICAO> can resume it"`.
  - `JourneyListModel.PlannedCard`: `pillText == "Planned"`, `progressText == "6 legs"`, `whereText` lists the chain
    starts: `"Can start at KBOS, EIDW or …"` for up to 3, `"Can start at any of N airports"` for more.
  - `JourneyListModel.CompleteCard`: `pillText == "Complete · ready for rotation"`, `distanceText` ends
    `" · 8:55 block"` from the block-minutes map (535), `whereText` the loop's airports in first-visit order joined by
    `" · "`.
  - `JourneyListModel.LegBar`: shares sum to 1 (±1e-9) and follow distance; two flown, the next striped; a connecting
    leg `joinsPrevious`.
  - `JourneyListModel.MapUnwrapsAntimeridian`: a loop RJTT → PANC → … → RJTT: no `mapLegs` entry has
    `|x2 − x1| > 320`; every point inside the box.
  - Update `JourneyListModel.EmptyAndCount` for the new `emptyText`.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R JourneyListModel` → fail.
- [ ] **Step 3: Implement.** The map: unwrap each destination's longitude to within 180° of the leg's origin
  (carrying the offset forward), project x = lon × cos(mid latitude), y = −lat, fit the bounds into 640 × 260 with a
  20 px margin keeping the aspect ratio, centred. In `app_main.cpp` build the block-minutes map for complete journeys
  only (sum of their legs' block) at both `JourneyListModel` constructions and every `reset`.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "The Journeys list model: cards with their leg bar and loop (D-307)".

### Task 4: The Journeys page and a demo of every state

**Files:**
- Modify: `qml/JourneysPage.qml`, `src/demo_journeys.cpp`, `src/demo_journeys.h` (comment),
  `tests/qt_models_test.cpp` (`JourneyListModel.DemoSeed`), `CMakeLists.txt` (new QML files)
- Create: `qml/JourneyCard.qml`, `qml/LegBar.qml`, `qml/LoopMap.qml`

**Interfaces:**
- Consumes: Task 3's roles; `Theme.journey`, `Theme.rotation`, `Theme.warn`, `Theme.warnSurface`.
- Produces: `JourneysPage { required property JourneyListModel journeys; signal newJourneyRequested() }` (Task 6 hooks
  the signal up).

- [ ] **Step 1: Write the failing test:** `JourneyListModel.DemoSeed` expects four demo journeys, one per state, in
  the order flying, paused, planned, complete.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R JourneyListModel.DemoSeed` → fail (two journeys).
- [ ] **Step 3: Implement** the demo's paused journey (one leg flown, no ship) and complete one (every leg flown with
  made-up settled flights, as 19a's demo makes them, numbered from the next free hundred), then the page per the
  mockup's screen 1: the title row with New Journey (`PrimaryButton`), a `ListView` of `JourneyCard`s (border by
  state, name, "⟲ KBOS Boston" badge, layout at the right; `LegBar` (flown filled, next striped by a static pattern,
  todo outlined, a connecting leg butted to its chain with no gap); the progress line; on the right `LoopMap` (a
  `Shape` per leg, flown solid in the state colour, the rest dotted `Theme.textSecondary`) with the pill under it,
  same width, centred). `emptyText` with the button when there are none. Every colour and size from `Theme.qml`
  (add `journeyCardMapWidth` and the like there).
- [ ] **Step 4: Run** `ctest --preset x64-debug` → pass; `cmake --build --preset x64-debug --target
  blocktime-app_qmllint` → only ReplayBar's info line; `BlockTime.exe --demo --grab %TEMP%\j.png --page 3` → check
  the four cards by eye against the mockup.
- [ ] **Step 5: Commit** "Journeys page: the list of journeys, a demo journey in every state (D-307)".

### Task 5: The New Journey form's model

**Files:**
- Create: `src/new_journey_model.h`, `src/new_journey_model.cpp`
- Modify: `tests/qt_models_test.cpp`, `CMakeLists.txt`

**Interfaces:**
- Consumes: `JourneyDraft`, `checkDraft` (Task 1); `AirlineSession::createJourney`, `updateJourney` (Task 2) through
  two `std::function`s so tests can use a bare database; `loadJourney`; `Catalog::airframes` for the layouts.
- Produces (`NewJourneyModel : QObject`, `QML_ELEMENT`, `QML_UNCREATABLE`):
  - Properties (all `NOTIFY changed`): `editing` (bool), `title` (`"New Journey"` | `"Edit legs · <name>"`),
    `name` (RW), `layouts` (list of layout names, catalog order), `layoutIndex` (RW), `layoutLocked`, `startIcao` (RW),
    `startText` (`"Boston Logan · Ships 4 and 6 parked here"`, `"Boston Logan"`, `"Not in the airport data"`),
    `startLocked`, `firstNumber` (RW, text), `skipDigits` (10 bools), `numbersLocked`, `rows` (list of `{seq, from,
    to, airport, distance, number, connecting, canConnect, locked, warning}` plus one trailing empty row to type the
    next airport), `totalText` (`"5 legs · 6,000 nm"`), `checks` (list of `{ok, text}`), `closeLoopText` (`"Close
    the loop → KBOS"`, `""` once closed or with no start), `refusal`, `canSave`, `saveText` (`"Create Journey"` |
    `"Save legs"`).
  - `Q_INVOKABLE void clear(); bool edit(qint64 journeyId); void setSkipDigit(int digit, bool on);
    void setLegDestination(int row, const QString& icao); void setConnecting(int row, bool on); void removeLeg(int
    row); void closeLoop(); bool save();` — `setLegDestination` on the trailing row adds a leg; an empty code on
    another row removes it.
  - `signals: void changed(); void saved(qint64 journeyId);`
  - Constructor: `NewJourneyModel(db::Database& db, const Catalog& catalog, CreateFn create, UpdateFn update,
    std::function<std::string()> now, QObject* parent = nullptr)` with
    `using CreateFn = std::function<std::optional<std::int64_t>(const JourneyDraft&, std::string*)>;` and
    `using UpdateFn = std::function<bool(std::int64_t, const JourneyDraft&, std::string*)>;`.

- [ ] **Step 1: Write the failing tests:**
  - `NewJourneyModel.MockupPartway`: start KBOS, the five legs of the mockup, BIKF and EIDW connecting → `rows` has 6
    entries (5 + the trailing one); row 1's `canConnect` false; row 5's `warning` ends `"past the layout's range"`;
    `checks` = `[{true, "4 legs or more"}, {true, "2,000 nm or more"}, {false, "Ends back at KBOS"}]`;
    `closeLoopText == "Close the loop → KBOS"`; `canSave` false; `saveText == "Create Journey"`.
  - `NewJourneyModel.CloseLoopThenCreate`: `closeLoop()` → `closeLoopText == ""`, `canSave` true; `save()` → `saved`
    emitted once with the new id, and `listJourneys` has it with the shown numbers.
  - `NewJourneyModel.TypedCodesUpperCasedAndTrimmed`: `setLegDestination(0, " cyyr ")` → row 0's `to == "CYYR"`;
    `"KB"` → `airport == "Not in the airport data"`, `number == ""`, `distance == ""`.
  - `NewJourneyModel.FirstLegCantConnect`: `setConnecting(0, true)` leaves row 0 unticked.
  - `NewJourneyModel.NumbersFollowSkips`: first number `"1200"`, digits 3 and 9 skipped → the rows' numbers match
    `assignFlightNumbers` for those legs; `"99"` → `refusal == "The starting flight number must be 100 to 9999."`.
  - `NewJourneyModel.EditLocksFlownLegs`: `edit()` on a journey with two flown legs → `editing`, `title == "Edit legs ·
    <name>"`, rows 0–1 `locked`, `layoutLocked`, `startLocked`, `numbersLocked`; changing row 0 is ignored;
    `saveText == "Save legs"`; a valid change and `save()` → `saved`.
  - `NewJourneyModel.LockedOriginShownAsCheck`: in edit mode, the leg before a flown leg changed → a `{false, "Leg 5
    was flown from BIKF, so leg 4 must end there."}` line in `checks`, `canSave` false.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R NewJourneyModel` → fail.
- [ ] **Step 3: Implement.** Every setter rebuilds the draft and calls `checkDraft(db, &catalog, draft)`; the three
  rule lines always show, a fourth (`"Leg 1 isn't connecting"`) only when it fails, then each refusal as a ✕ line.
  `startText`'s ships: delivered ships of the picked layout parked at the start, not returned ("Ship 4", "Ships 4 and
  6", "Ships 4, 6 and 7").
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "New Journey's model: the draft checked as it's typed (D-307)".

### Task 6: The New Journey page and its wiring

**Files:**
- Create: `qml/NewJourneyPage.qml`
- Modify: `qml/JourneysPage.qml` (a view switch like FleetPage's), `qml/Main.qml`, `src/app_main.cpp`,
  `CMakeLists.txt`, `README.md` (`--new-journey`)

**Interfaces:**
- Consumes: `NewJourneyModel` (Task 5), `JourneysPage.newJourneyRequested` (Task 4).
- Produces: `JourneysPage { required property JourneyListModel journeys; required property NewJourneyModel
  newJourney }`; the `--new-journey` start-up flag (opens the form on Journeys; with `--demo` it's filled with the
  mockup's part-way draft, for `--grab`).

- [ ] **Step 1: Implement** the page per the mockup's screen 3: the title and Cancel; Name, Layout (`ComboBox`),
  Start and end (code field) with `startText`; Starting flight no. and Skip last digits (ten toggles 0–9) above the
  rows; the rows (#, From, →, To field, airport with its warning in `Theme.warn`, distance, number, Connecting box,
  ✕), locked rows read-only and dimmed; the footer (Close the loop, `totalText`, the checks one per line in smaller
  text, ✓ `Theme.good` / ✕ `Theme.bad`, Create disabled unless `canSave`), the
  `refusal` under it. In `app_main.cpp` create the model (create/update through the session, `now` the UTC instant),
  pass it in, and on `saved` reset the journeys list (with block minutes) and the fleet. `--new-journey` parsing next
  to `--fly`.
- [ ] **Step 2: Run** `ctest --preset x64-debug` → pass; qmllint → only ReplayBar's info line.
- [ ] **Step 3: Check by eye:** `BlockTime.exe --demo --new-journey --grab %TEMP%\nj.png` against the mockup's
  screen 3 (rows, the range warning on OMDB, the ✕ Ends back at KBOS, Create disabled).
- [ ] **Step 4: Commit** "New Journey: the form, Create, and --new-journey for checking it (D-307)".

### Task 7: Docs, version, review and release build

**Files:**
- Modify: `CMakeLists.txt` (0.27.0), `docs/journeys.md` ("As built in 19b"), `docs/roadmap.md` (19b done),
  `docs/decisions.md` (D-312 updated with anything decided while building), `docs/progress.md`, `README.md`

- [ ] **Step 1:** Version 0.27.0; docs as listed; the README's `--new-journey` line.
- [ ] **Step 2:** `superpowers:requesting-code-review` on the milestone's commits, then
  `superpowers:receiving-code-review` for the findings.
- [ ] **Step 3: Verify:** `cmake --build --preset x64-debug` and `x64-release` with no warnings; `ctest` passes on
  both; qmllint only ReplayBar's info line; release `--demo --grab` of `--page 3` and `--new-journey` checked by eye.
- [ ] **Step 4:** Progress entry with "on your next run you should see": the Journeys list (empty: "No journeys yet."
  and New Journey); New Journey creating a real journey from KBOS (or Dave's choice) with its numbers; the card it
  makes, Planned. No sim test (D-174): nothing here talks to the sim, and nothing can be flown until 19c.
- [ ] **Step 5: Commit** "0.27.0: milestone 19b, the Journeys list and New Journey (D-311, D-312)" and push `main`
  (D-121).
