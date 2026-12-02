# Milestone 19d — Journey Fixes and Conveniences Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** after using 19c, Dave asked for these changes. Journeys in the sidebar always shows the list. A card can
clone its journey into New Journey. The form gets Save Airport, hides the add-a-leg row once the loop is closed, and
gets Reverse Legs. A journey's page draws its maps on the dark tiles, including a map for a leg to fly. Every unflown
leg lists the ships parked at its origin, and clicking one flies that leg. Cancel and Delete buttons are red, and
Delete asks in a popup.

**Architecture:** the core gets two small changes. A great-circle point helper (`geo.h`) draws the maps' lines, and the
journey store accepts a chosen start leg (no migration). `NewJourneyModel` gets `loopClosed`, `reverseLegs()` and
`cloneFrom(id)`. `JourneyPageModel` gets each leg's ships, `flyLeg(leg, ship)` and the maps' route legs. `RouteMap`
draws journey legs on its tiles. A shared `ConfirmDialog` and a `DangerButton` handle the popups and red buttons. QML
only displays. Every rule is in C++ with a test.

**Tech Stack:** C++20 (MSVC), SQLite through the sqlite3 C API, GoogleTest, Qt 6 / QML (Basic style), Qt Location
(CARTO Dark Matter tiles, D-059).

**Spec:** `docs/journeys.md` ("Milestone 19d", and "Lifecycle" for the rules it keeps); D-316 (Dave's), D-317
(Claude's calls in this plan, approved by Dave), D-307 to D-315 in `docs/decisions.md`.

## Findings and Claude's calls (D-317, approved by Dave on 2026-12-02)

**Dave's answers (2026-12-02):** free flights are never journey legs, and legs are flown in loop order (both stand).
Return airplane is red too. Every proposal from the brainstorm was approved: the sidebar, Clone, Save Airport, the
closed loop, Reverse Legs, the maps, ships per leg, red buttons and the Delete popup.

- **The next leg with nothing flown** is today's first chain start at the ship's airport (`deriveState`,
  `journey_store.cpp`). In west-style loops an airport can start two chains (KSAN–KSLC–KABQ–KSLC–KBOS–KSAN has KSLC on
  legs 2 and 4), so a ship clicked on leg 4 would plan leg 2. Fix without a migration:
  - With nothing flown and a leg planned, the planned leg is the next leg.
  - `nextLegPlan` takes an optional chosen leg, used only while nothing is flown or planned, and only when that leg
    starts a chain at the ship's airport.
  - Planning (`journeyLegRefusal` in `planned_flight.cpp`) accepts such a leg under the same rule.
  - Closing the form without dispatching leaves the ship on the journey, and its next leg falls back to the first
    match, as Start does today.
- **Ships per leg are worked out in the page model** from facts 19c already reads (`JourneyPageFacts::layoutShips`:
  airport, journey name, planned flight, awaiting delivery). No core change is needed. Which ships are listed and
  which are clickable is in Global Constraints.
- **A click does it all:** `JourneyPageModel::flyLeg` runs start, resume or nothing (flying) through the existing
  actions, then emits `flyRequested(airplaneId, legIndex)`. `DispatchModel::openForJourneyLeg(airplaneId, legIndex)`
  opens the form for that leg. The Start and Resume buttons keep attaching only (D-314).
- **Maps:** Qt Location's `MapPolyline` has no dash style, and a `Shape` projected over the map breaks at the
  antimeridian. So legs to fly are drawn as small dots (`MapQuickItem`) at great-circle points, and flown legs as a
  `MapPolyline` through the points. The points come from C++ (`greatCirclePoints`), with dots spaced so a single leg
  gets about 40 and the whole loop about 300 in all. With no tile URL, Whole journey keeps the `LoopMap`, and a leg
  to fly shows `RouteMap`'s no-key line.
- **Clone:** `NewJourneyModel::cloneFrom(id)` runs `clear()` (which picks the offered starting number), then copies
  the layout, start, legs (destination and connecting, no `legId`) and skipped digits. The name stays blank and the
  form isn't in editing mode.
- **Closed loop:** `rows()` leaves out the trailing row while `loopClosed()`. `closeLoopText()` is already "" then.
- **Reverse Legs** is offered while the loop is closed and nothing is locked. Reversed leg k (1-based, k ≥ 2) is
  connecting when old leg n − k + 2 was. Leg 1 is never connecting.
- **Save Airport** goes on the trailing row only (other rows apply when you leave the field). It has
  `focusPolicy: Qt.NoFocus`, so the field doesn't lose focus and apply the code a second time. It calls the same
  function Enter does, and is disabled while the field is empty.
- **Red:**
  - Every Cancel and Delete button, and every confirming Return or Cancel flight, gets `SecondaryButton`'s
    `tone: Theme.bad`. A popup's confirming button is a new filled `DangerButton`.
  - A new `ConfirmDialog.qml` replaces WorkingCard's own dialog and 19c's in-place Delete question. Its other button
    reads "Keep it".
  - Return airplane keeps its in-place question. It's already red.
- **The sidebar** emits `navClicked(index)` on every click, even for the page already shown. Main calls
  `journeysPage.showList()` for index 3.
- No migration. Version **0.29.0**.

## Global Constraints

- Free flights are never journey legs; legs are flown in loop order; one ship per journey (D-316, D-307, D-309).
- **Listed ships**, per unflown leg: ships of the journey's layout, in the fleet (`returned_on` null), delivered,
  parked at the leg's origin, and either on no journey with no planned flight, or the journey's own ship. A connecting
  leg lists only the journey's own ship. Flown legs and a complete journey list none. Order by ship number, text
  "Ship 4".
- **Clickable:**
  - Planned journey: a leg that isn't connecting, with an idle ship.
  - Paused: the next leg, with an idle ship.
  - Flying: the next leg, with the journey's own ship, while that leg isn't planned.
  - Everything else is listed but dimmed (`Theme.textMuted`).
- The chosen start leg is honoured only while nothing is flown or planned and the leg is a chain start at the ship's
  airport (D-317).
- Clone: the name is blank; the starting number is New Journey's offered one; the loop is closed (D-316).
- Reverse Legs: same start; a connecting chain stays one chain from its other end. Example: KBOS → CYYR → BIKF → EIDW
  becomes EIDW → BIKF → CYYR → KBOS (D-316).
- Red is `Theme.bad` (`#EF4444`). Every Cancel and Delete is red, and Return airplane too. Delete asks in a popup
  with "Keep it" and a red Delete.
- QML only displays. Every text comes from C++ with a test. Every QML file has `pragma ComponentBehavior: Bound`,
  `required` properties, the GPL header and `import BlockTime`. No continuous animation. Every colour and size is in
  `Theme.qml`. Design for a maximized 1920×1080 window (D-248).
- No warnings at `/W4 /permissive- /utf-8`. `x64-debug` and `x64-release` build and pass `ctest`. qmllint reports
  only ReplayBar's old info line. Dave runs the release build.
- `--demo` and `--grab` only touch the scratch copy (D-226).
- Version **0.29.0**.

## Review Focus

1. **An airport that starts two chains** (Mountain Loop, KSLC on legs 2 and 4): a ship clicked on leg 4 must plan leg
   4 (KSLC–KBOS), and a stale planned-leg check must not refuse it. Tests in Task 1
   (`JourneyStoreTest.ChosenStartLegPlanned`, `ChosenStartLegRefusedOnceFlown`).
2. **Reverse with a connecting chain** (KBOS → CYYR → BIKF → EIDW → KBOS, legs 2–3 connecting): the reversed
   journey's legs 3–4 are connecting and legs 1–2 aren't; the draft still passes `checkDraft`. Test in Task 2
   (`NewJourneyRig.ReverseKeepsChains`).
3. **Save Airport clicked with the code still in focus:** the leg is added once, not twice. This is QML-only, so
   check it by hand in Task 3 Step 6: type, click, and count the rows.
4. **A Pacific loop across the antimeridian:** the great-circle points between RJTT and PHNL keep longitudes in
   [−180, 180] and step across ±180 without a jump through 0. Test in Task 1 (`Geo.GreatCircleCrossesAntimeridian`).
   Check Demo Pacific's map by eye in Task 7.
5. **A flying journey whose next leg is planned:** its own ship is listed but not clickable, and a stale `flyLeg`
   click sets the store's refusal in `message` and doesn't emit `flyRequested`. Test in Task 4
   (`JourneyPageModel.PlannedNextLegNotClickable`).

---

### Task 1: Great circles and a chosen start leg (core)

**Files:**
- Modify: `src/geo.h`, `src/geo.cpp`, `tests/geo_test.cpp`
- Modify: `src/journey_store.h`, `src/journey_store.cpp` (`deriveState`, `nextLegPlan`)
- Modify: `src/planned_flight.cpp` (`journeyLegRefusal`)
- Test: `tests/journey_store_test.cpp`

**Interfaces:**
- Produces:
  ```cpp
  // geo.h
  struct LatLon { double lat = 0, lon = 0; };
  // Points along the great circle from 1 to 2, both ends included: `segments` + 1 points (segments >= 1), by
  // spherical interpolation. Longitudes in [-180, 180].
  std::vector<LatLon> greatCirclePoints(double lat1Deg, double lon1Deg, double lat2Deg, double lon2Deg, int segments);

  // journey_store.h
  // True when leg i can be a started journey's first leg: nothing flown, no leg planned, the leg starts a chain (isn't
  // connecting) and its origin is `shipIcao`.
  bool canStartAtLeg(const JourneyView& j, std::size_t i, std::string_view shipIcao);
  // nextLegPlan gains a chosen leg, honoured when canStartAtLeg; otherwise ignored (the derived next leg is used).
  std::optional<JourneyLegPlan> nextLegPlan(db::Database& db, const FlightAirplane& airplane, std::string* error,
                                            std::optional<std::size_t> chosenLeg = std::nullopt);
  ```
  `deriveState`: with a ship, nothing flown and a leg planned, `nextLeg` is that leg. `journeyLegRefusal` accepts
  `f.journeyLegId` when it's the next leg, or when it's leg i with `canStartAtLeg(*journey, i, f.originIcao)`.

- [ ] **Step 1: Write the failing tests**
  - `geo_test.cpp`:
    - `Geo.GreatCircleEnds`: `greatCirclePoints(32.73, -117.19, 40.64, -73.78, 10)` has 11 points. The first is
      (32.73, −117.19) and the last is (40.64, −73.78), within 1e-9.
    - `Geo.GreatCircleIsOnTheCircle`: for the same points, every point's `distanceMeters` from the start plus its
      distance to the end equals the whole distance within 1 m.
    - `Geo.GreatCircleCrossesAntimeridian`: RJTT (35.55, 139.78) to PHNL (21.32, −157.92), 20 segments. Every lon is
      in [−180, 180]. No two neighbours differ by more than 20° in longitude, except across ±180 (|Δlon| > 340).
      Exactly one such step.
  - `journey_store_test.cpp`:
    - `JourneyStoreTest.ChosenStartLegPlanned`: `create(west())`, `moveShip(bos_, "KSLC")`, `startJourney` →
      `nextLeg == 1` (unchanged). `nextLegPlan(db_, a, &error, 3)` → `destinationIcao == "KBOS"`, `legNumber == 4`.
      Planning it with `createPlannedFlight(FlightDraft::forJourneyLeg(...).toNew(...))` succeeds. Then
      `loadJourney(...)->nextLeg == 3` and `legs[3].planned`. `nextLegPlan(db_, a, &error)` with no choice also gives
      leg 4 (the form's reopen check).
    - `JourneyStoreTest.ChosenStartLegIgnoredWhenNotAChainStart`: North Atlantic, ship at KBOS, started. The choice
      3 (BIKF–EIDW, connecting) is ignored: the plan is leg 1, KBOS–CYYR.
    - `JourneyStoreTest.ChosenStartLegRefusedOnceFlown`: west from KSLC, leg 2 flown with `fly`, ship moved back to
      KSLC. `nextLegPlan(..., 3)` gives the derived next leg (index 2, KABQ origin) and its refusal "Ship 3 is at
      KSLC; Mountain Loop's next leg starts at KABQ.". Planning a `NewPlannedFlight` with `journeyLegId = legs[3].id`
      is refused with "That isn't Mountain Loop's next leg (leg 3, KABQ–KSLC)."
    - `JourneyStoreTest.CanStartAtLeg`: west, nothing flown. `canStartAtLeg(j, 1, "KSLC")` and `(j, 3, "KSLC")` are
      true; `(j, 3, "KSAN")` is false. North Atlantic: `(j, 2, "BIKF")` is false (connecting).

- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R "Geo|JourneyStoreTest"`
  Expected: build errors (`greatCirclePoints`, `canStartAtLeg` undeclared).

- [ ] **Step 3: Implement** `greatCirclePoints` (slerp on unit vectors; normalise lon with `remainder(lon, 360)`),
  `canStartAtLeg`, the planned-leg rule in `deriveState`, the chosen leg in `nextLegPlan`, and the acceptance in
  `journeyLegRefusal`.

- [ ] **Step 4: Run them and see them pass, then the whole suite**

  Run: `ctest --preset x64-debug`
  Expected: all tests pass.

- [ ] **Step 5: Commit**

  ```powershell
  git add src/geo.h src/geo.cpp src/journey_store.h src/journey_store.cpp src/planned_flight.cpp tests/geo_test.cpp tests/journey_store_test.cpp
  git commit -m "A journey can start on the leg Dave picks; great-circle points for the maps (D-316, D-317)"
  ```

### Task 2: The form's closed loop, Reverse Legs and Clone (model)

**Files:**
- Modify: `src/new_journey_model.h`, `src/new_journey_model.cpp`
- Test: `tests/qt_models_test.cpp` (the `NewJourneyRig` fixture, line ~750). If MSVC's C1128 section limit is hit,
  move the `NewJourneyRig` tests into a new `tests/new_journey_model_test.cpp`, listed in `CMakeLists.txt` next to
  `tests/journey_page_model_test.cpp`.

**Interfaces:**
- Produces:
  ```cpp
  Q_PROPERTY(bool loopClosed READ loopClosed NOTIFY changed)  // legs exist and the last ends at the start
  Q_PROPERTY(bool canReverse READ canReverse NOTIFY changed)  // loopClosed && no leg locked
  Q_INVOKABLE void reverseLegs();            // no-op unless canReverse
  Q_INVOKABLE bool cloneFrom(qint64 journeyId);  // false if it doesn't exist
  ```
  `rows()` has no trailing row while `loopClosed()`.

- [ ] **Step 1: Write the failing tests** (in `NewJourneyRig`; the KSAN legs need `addJourneyAirports`' airports, so
  use any loop it has, e.g. KSAN → KSLC → KABQ → KBOS → KSAN):
  - `NewJourneyRig.ClosedLoopHasNoTrailingRow`: start KSAN, type KSLC, KABQ, KBOS, then `closeLoop()` (4 legs).
    `loopClosed()` is true, `rows().size() == 4` (legs only), the last row has `trailing == false`, and
    `closeLoopText()` is "". `setLegDestination(3, "KSLC")` (the last leg changed) makes `loopClosed()` false. Then
    `rows().size() == 5`, the last row is trailing, and `closeLoopText() == "Close the loop → KSAN"`.
  - `NewJourneyRig.ReverseLegs`: KSAN → KSLC → KABQ → KBOS → KSAN, `reverseLegs()` → the destinations are KBOS,
    KABQ, KSLC, KSAN. The start is still KSAN, and `canSave()` is unchanged.
  - `NewJourneyRig.ReverseKeepsChains`: start KBOS, legs CYYR, BIKF (connecting), EIDW (connecting), KBOS. After
    `reverseLegs()` the destinations are EIDW, BIKF, CYYR, KBOS, and connecting is false, false, true, true. The
    chain EIDW → BIKF → CYYR → KBOS is entered at EIDW (reversed leg k is connecting when old leg n − k + 2 was).
    `checks()` has no ✕ about a connecting first leg.
  - `NewJourneyRig.ReverseOfferedOnlyWhenClosedAndUnlocked`: `canReverse()` is false with the loop open. Editing a
    journey with a flown leg, `canReverse()` is false, and `reverseLegs()` leaves the legs unchanged.
  - `NewJourneyRig.CloneFromJourney`: a created journey (name "West", skipping 3 and 9). `cloneFrom(id)` → `editing()`
    is false, `name()` is "", the layout and `startIcao()` are the journey's, and the legs and connecting flags are
    the journey's. `skipDigits()` has 3 and 9 on. `firstNumber()` equals what `clear()` offers (above every journey
    number). `loopClosed()` is true. With a name typed, `save()` creates a second journey whose leg numbers don't
    clash.

- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R NewJourney`
  Expected: build errors (`loopClosed`, `reverseLegs`, `cloneFrom` undeclared).

- [ ] **Step 3: Implement** `loopClosed`, `canReverse`, `reverseLegs` (rebuild `draft_.legs` from the stops in
  reverse with the connecting rule above, then `recheck()`), `cloneFrom`, and the trailing row's condition in `rows()`.

- [ ] **Step 4: Run them and see them pass**

  Run: `ctest --preset x64-debug -R NewJourney`
  Expected: PASS.

- [ ] **Step 5: Commit**

  ```powershell
  git add src/new_journey_model.h src/new_journey_model.cpp tests/qt_models_test.cpp
  git commit -m "New Journey: a closed loop has no add row; Reverse Legs and Clone (D-316)"
  ```

### Task 3: The list, the form and the sidebar (QML)

**Files:**
- Modify: `qml/Sidebar.qml`, `qml/Main.qml`, `qml/JourneysPage.qml`, `qml/JourneyCard.qml`, `qml/NewJourneyPage.qml`

**Interfaces:**
- Consumes: Task 2's `loopClosed`, `canReverse`, `reverseLegs()`, `cloneFrom(id)`.
- Produces: `Sidebar.navClicked(int index)` (emitted on every NavButton click, after setting `currentIndex`);
  `JourneysPage.showList()` (sets `formOpen` and `journeyOpen` false); `JourneyCard.cloneRequested(int journeyId)`.

- [ ] **Step 1: The sidebar.** In `Sidebar.qml`, the NavButton's `onClicked` sets `currentIndex` and emits
  `navClicked(index)`. Give `JourneysPage` an `id: journeysPage` in `Main.qml`. On `navClicked`, if `index === 3`,
  call `journeysPage.showList()`.
- [ ] **Step 2: Clone.** `JourneyCard` gets a `SecondaryButton` "Clone This Journey" at the bottom of its right column,
  under the status. Clicking it emits `cloneRequested(journeyId)`. It must not also open the page: the button takes
  the press before the card's TapHandler, or the handler excludes the button. In `JourneysPage`, `cloneRequested`
  calls `newJourney.cloneFrom(id)` and, when true, sets `formOpen = true`.
- [ ] **Step 3: Save Airport.** On `NewJourneyPage`'s trailing row, put a `SecondaryButton` "Save Airport" to the
  right of the To field. Set `focusPolicy: Qt.NoFocus` and `enabled: field.text.trim() !== ""`. It calls the same
  function the field's Enter calls.
- [ ] **Step 4: Closed loop and Reverse Legs.** Close the loop shows only when `closeLoopText !== ""` (unchanged; it's
  "" when closed). A `SecondaryButton` "Reverse Legs" sits beside the total line, with
  `visible: model.canReverse`, and calls `model.reverseLegs()`.
- [ ] **Step 5: Lint and build**

  Run: `cmake --build --preset x64-debug --target blocktime-app_qmllint; cmake --build --preset x64-debug`
  Expected: qmllint reports only ReplayBar's old info line; no warnings.

- [ ] **Step 6: Check by eye** (debug build, `--demo`, never Dave's airline). Expected results:
  - Journeys → Demo North Atlantic's page → click Journeys in the sidebar → the list.
  - New Journey → click Journeys → the list. New Journey again opens empty.
  - Clone This Journey on Demo Pacific → the form with its legs, a blank name, no add row, and Reverse Legs.
  - Reverse → the legs run the other way.
  - Change the last leg's To → the add row and Close the loop return.
  - Type a code in the add row and click Save Airport → exactly one leg is added.
- [ ] **Step 7: Commit**

  ```powershell
  git add qml/Sidebar.qml qml/Main.qml qml/JourneysPage.qml qml/JourneyCard.qml qml/NewJourneyPage.qml
  git commit -m "Journeys in the sidebar shows the list; Clone, Save Airport and Reverse Legs on screen (D-316)"
  ```

### Task 4: Ships per leg, flyLeg and the route legs (page model)

**Files:**
- Modify: `src/journey_page_model.h`, `src/journey_page_model.cpp`
- Test: `tests/journey_page_model_test.cpp`

**Interfaces:**
- Consumes: `JourneyPageFacts::layoutShips` (19c), `greatCirclePoints` (Task 1), `Actions.start` / `Actions.resume`.
- Produces:
  ```cpp
  // rows(): a "leg" row gains  ships: [{airplaneId, text: "Ship 4", clickable}]
  // detail(): "toFly" gains     ships (the same list), routeLegs
  //           "whole" gains     routeLegs
  // routeLegs: [{line: [QGeoCoordinate], dots: [QGeoCoordinate]}] per leg shown; a flown leg has line (dots empty),
  // a leg to fly has dots (line empty). Whole: every leg, dot spacing totalNm / 300; a leg to fly: that leg alone,
  // its distance / 40. A line uses one point per 50 nm, at least 2.
  Q_INVOKABLE bool flyLeg(int legIndex, qint64 airplaneId);
  signals: void flyRequested(qint64 airplaneId, int legIndex);
  ```
  `flyLeg`: refuses (sets `message`, returns false, no signal) when that ship isn't clickable on that leg. Planned:
  `actions_.start`. Paused: `actions_.resume`. Flying: no action. Then `journeyChanged()` when it wrote, and
  `flyRequested`. A refused start or resume puts the store's error in `message`.

- [ ] **Step 1: Write the failing tests** (`handMadeFacts` with `layoutShips` filled by hand):
  - `JourneyPageModel.ShipsOnPlannedLegs`: a planned 5-stop loop with Ship 4 idle at the start, Ship 6 idle at leg
    3's origin, and Ship 7 at leg 3's origin with `journeyName` "Other". Leg 1's row has ships `[{4, "Ship 4", true}]`
    and leg 3's has `[{6, "Ship 6", true}]` (Ship 7 isn't listed). The selected leg 3's `detail().ships` is the same.
  - `JourneyPageModel.ConnectingLegListsOnlyItsShip`: a flying journey whose next leg is connecting, with its own
    Ship 4 at that origin and idle Ship 6 there too. That leg lists `[{4, clickable true}]` only.
  - `JourneyPageModel.PausedOnlyNextLegClickable`: paused, next leg 3. Idle Ship 6 at leg 3's origin is clickable.
    Idle Ship 8 at leg 5's origin is listed but not clickable.
  - `JourneyPageModel.FlyingOtherShipsDimmed`: flying with Ship 4 at the next leg's origin, idle Ship 6 there too.
    Ship 4 is clickable and Ship 6 isn't.
  - `JourneyPageModel.FlownLegsListNoShips`: every flown leg's `ships` is empty, as on a complete journey.
  - `JourneyPageModel.FlyLegStartsThenRequests`: planned. `flyLeg(2, 6)` calls `start(id, 6)` once and emits
    `flyRequested(6, 2)` once (QSignalSpy). A start that fails with "nope" → `flyLeg` returns false, `message() ==
    "nope"`, no signal.
  - `JourneyPageModel.FlyLegResumes`: paused. `flyLeg(next, 6)` calls `resume`, not `start`, and emits.
  - `JourneyPageModel.PlannedNextLegNotClickable`: flying, next leg `planned`. Ship 4 is listed with `clickable`
    false. `flyLeg(next, 4)` returns false, `message()` isn't empty, no signal.
  - `JourneyPageModel.RouteLegs`: whole has one `routeLegs` entry per leg, flown ones with `line` and the rest with
    `dots`. The first dot of a leg to fly is its origin (within 1e-6). A leg-to-fly detail has one entry with about
    41 dots.

- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R JourneyPageModel`
  Expected: build errors (`flyLeg`, `flyRequested` undeclared).

- [ ] **Step 3: Implement** the ship list per leg (one private helper, `legShips(std::size_t leg)`, used by `build()`
  and `detail()`), `flyLeg`, and `routeLegs` (a private helper building `QGeoCoordinate`s from `greatCirclePoints`).
  `blocktime-qt-tests` already links `Qt6::Positioning`; link it to the models' library too if it's missing.

- [ ] **Step 4: Run them and see them pass**

  Run: `ctest --preset x64-debug -R JourneyPageModel`
  Expected: PASS.

- [ ] **Step 5: Commit**

  ```powershell
  git add src/journey_page_model.h src/journey_page_model.cpp tests/journey_page_model_test.cpp
  git commit -m "A journey's page lists the ships at each leg's origin and flies a leg from one (D-316, D-317)"
  ```

### Task 5: Maps on tiles, ship chips and the form for a chosen leg (QML and dispatch)

**Files:**
- Modify: `qml/RouteMap.qml`, `qml/JourneyLegPanel.qml`, `qml/JourneyLegList.qml`, `qml/JourneyPage.qml`,
  `qml/JourneysPage.qml`, `qml/Main.qml`, `qml/Theme.qml`
- Modify: `src/dispatch_model.h`, `src/dispatch_model.cpp`

**Interfaces:**
- Consumes: Task 4's `ships`, `routeLegs`, `flyLeg`, `flyRequested`; Task 1's `nextLegPlan(..., chosenLeg)`.
- Produces:
  ```cpp
  Q_INVOKABLE bool openForJourneyLeg(int airplaneId, int legIndex = -1);  // -1: the derived next leg
  ```
  ```qml
  // RouteMap
  property var legs: []  // routeLegs: drawn on tiles only; fitted when there's no track
  ```
  New Theme tokens: `journeyDotSize` (4) and `journeyDotColour` (`textSecondary`).

- [ ] **Step 1: Dispatch.** `openForJourneyLeg(airplaneId, legIndex)` passes
  `legIndex >= 0 ? std::optional<std::size_t>(legIndex) : std::nullopt` to `nextLegPlan`. Existing callers (Fleet,
  the page's Continue Journey) are unchanged.
- [ ] **Step 2: RouteMap legs.** Inside the MapView, add a `MapItemView` of `MapPolyline`s (`line`, `Theme.journey`,
  `Theme.routeLineWidth`) and one of `MapQuickItem` dots over every leg's `dots` (a flat list made in QML from
  `legs`). Without a track, `fitTrack` fits a `QtPositioning.path` of every point in `legs`. Nothing is drawn when
  `hasTiles` is false.
- [ ] **Step 3: The panel.**
  - Whole journey: a `RouteMap` with `legs: detail.routeLegs` when `mapTileUrl !== ""`, else the `LoopMap`.
  - A leg to fly: the panel's `RouteMap` is visible for it too, with `legs: detail.routeLegs` and no track.
  - Under the leg to fly's heading, a "Parked at <origin>:" line and one button per `detail.ships`: `PrimaryButton`
    when `clickable` (calls `model.flyLeg(leg, airplaneId)`), else a disabled `SecondaryButton`.
  - No line when the list is empty.
- [ ] **Step 4: The list.** Each leg row with `ships` shows them as small text links under its sub line:
  `Theme.accent` when clickable, `Theme.textMuted` otherwise. Clicking a clickable one calls `flyLeg`; clicking
  elsewhere on the row still selects it.
- [ ] **Step 5: Wiring.** `JourneyPage` forwards `model.flyRequested` as `flyLeg(airplaneId, legIndex)`;
  `JourneysPage` as `flyLegRequested(airplaneId, legIndex)`. `Main.qml` calls
  `window.dispatch.openForJourneyLeg(airplaneId, legIndex)` and shows Your Flight when it's true.
- [ ] **Step 6: Lint, build and test**

  Run: `cmake --build --preset x64-debug; cmake --build --preset x64-debug --target blocktime-app_qmllint; ctest --preset x64-debug`
  Expected: no warnings; qmllint reports only ReplayBar's line; all tests pass.

- [ ] **Step 7: Check by eye** (debug `--demo`). Expected results:
  - Demo North Atlantic's Whole journey shows tiles, solid flown legs and dotted legs to fly.
  - Its next leg shows a dotted map and "Parked at …" with its ship clickable.
  - Demo West (planned) lists idle ships on chain starts. Clicking one opens Your Flight's form for that leg.
  - Demo Pacific's map crosses the antimeridian without a line across the world. If the fit is wrong there, centre on
    the loop's middle instead and note it in progress.
- [ ] **Step 8: Commit**

  ```powershell
  git add qml/RouteMap.qml qml/JourneyLegPanel.qml qml/JourneyLegList.qml qml/JourneyPage.qml qml/JourneysPage.qml qml/Main.qml qml/Theme.qml src/dispatch_model.h src/dispatch_model.cpp
  git commit -m "Journey maps on the dark tiles; click a parked ship to fly its leg (D-316, D-317)"
  ```

### Task 6: Red Cancel and Delete, and the Delete popup (QML)

**Files:**
- Create: `qml/DangerButton.qml`, `qml/ConfirmDialog.qml`
- Modify: `qml/AddAircraftPage.qml`, `qml/AircraftPage.qml`, `qml/DispatchForm.qml`, `qml/JourneyPage.qml`,
  `qml/NewJourneyPage.qml`, `qml/WorkingCard.qml`, `CMakeLists.txt` (the QML module's file list)

**Interfaces:**
- Produces:
  ```qml
  // DangerButton: PrimaryButton's shape, filled Theme.bad (darker when down, lighter when hovered), white text.
  // ConfirmDialog: modal, centred on the overlay, styled like CloseFlightDialog.
  property string question       // bold line
  property string detail         // secondary line, hidden when ""
  property string confirmText    // the red button
  property string keepText: "Keep it"
  signal confirmed()
  signal kept()
  ```

- [ ] **Step 1: The components.** Write `DangerButton.qml` and `ConfirmDialog.qml`, and add both to the QML module in
  `CMakeLists.txt`.
- [ ] **Step 2: Red buttons.** Add `tone: Theme.bad` to these buttons:
  - AddAircraftPage's Cancel, AircraftPage's reread Cancel, DispatchForm's Cancel and NewJourneyPage's Cancel.
  - JourneyPage's Delete and its ship choice's Cancel.
  - Return airplane and its confirming "Return Ship N" are red already.
- [ ] **Step 3: The popups.**
  - JourneyPage's Delete calls `model.askDelete()`. A `ConfirmDialog` with `question: model.deleteQuestion`,
    `detail: model.deleteText` and `confirmText: "Delete"` opens while `model.confirmingDelete`.
  - `confirmed` → `model.confirmDelete()`, `kept` (and closing with Esc) → `model.cancelDelete()`.
  - Remove the in-place question's Text, Cancel and Delete.
  - WorkingCard's own Dialog becomes a `ConfirmDialog` (question "Cancel <flight>? It's free.", confirmText "Cancel
    flight").
- [ ] **Step 4: Lint and build**

  Run: `cmake --build --preset x64-debug --target blocktime-app_qmllint; cmake --build --preset x64-debug`
  Expected: qmllint reports only ReplayBar's line; no warnings.

- [ ] **Step 5: Check by eye** (debug `--demo`). Expected results:
  - Every Cancel and Delete is red.
  - Delete on Demo Pacific opens the popup. Keep it closes it with nothing deleted. Delete returns to the list
    without Demo Pacific (scratch copy only).
- [ ] **Step 6: Commit**

  ```powershell
  git add qml/DangerButton.qml qml/ConfirmDialog.qml qml/AddAircraftPage.qml qml/AircraftPage.qml qml/DispatchForm.qml qml/JourneyPage.qml qml/NewJourneyPage.qml qml/WorkingCard.qml CMakeLists.txt
  git commit -m "Cancel and Delete are red; Delete asks in a popup (D-316, D-317)"
  ```

### Task 7: Version, docs, release check and review

**Files:**
- Modify: `CMakeLists.txt` (`project(blocktime VERSION 0.29.0 ...)`), `docs/journeys.md` (an "As built in 19d"
  section), `docs/roadmap.md` (19d **Done**), `docs/decisions.md` (a D-318 for calls made while building, if any),
  `docs/progress.md`, `README.md` (only if a step changed)

- [ ] **Step 1:** Set the version to 0.29.0.
- [ ] **Step 2: Build both presets and run the tests**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug; cmake --build --preset x64-release; ctest --preset x64-release`
  Expected: no warnings, every test passes in both.
- [ ] **Step 3: Release `--demo --grab` checks**, by eye:
  - `--journey "Demo North Atlantic"` (whole map on tiles).
  - `--journey "Demo North Atlantic" --leg <next>` (dotted leg map, a clickable ship).
  - `--journey "Demo West"` (planned: ships on chain starts).
  - `--journey "Demo Pacific"` (antimeridian).
  - `--new-journey` (no add row once closed, Reverse Legs).
- [ ] **Step 4: Review.** Run `requesting-code-review` with a fresh reviewer, then `receiving-code-review` for its
  findings. Fix the Critical and Important ones; list the minor ones in progress.
- [ ] **Step 5: Docs.**
  - Write "As built in 19d" in `docs/journeys.md`.
  - Mark 19d done in the roadmap.
  - Add a progress entry with "On your next run you should see" (no sim test needed: these are screens), plus
    anything unverified.
  - Add any building calls to D-318 (Proposed).
- [ ] **Step 6: Commit and push** (D-121: the session that finishes a milestone pushes `main`)

  ```powershell
  git add -A
  git commit -m "0.29.0: milestone 19d, journey fixes and conveniences (D-316, D-317)"
  git push origin main
  ```
