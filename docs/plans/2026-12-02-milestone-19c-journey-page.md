# Milestone 19c — A Journey's Page Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** each journey gets its own page, opened from its card on the Journeys list: the header with its state and
tiles (legs, block, profit), the buttons for what it can do now (Start, Continue Journey, Pause, Resume, Edit legs,
Delete), a leg list that opens at the next leg, and the selected leg's panel: a flown leg's track, times, ground
services and money; a leg to fly's preview at full load; or the whole loop's map.

**Architecture:** a new plain-C++ unit, `journey_page.h`, gathers a journey's facts in one read: the journey, each
flown leg's flight, plan facts and measurements, each unflown leg's load and money preview, and the ships that could
start or resume it. A new `JourneyPageModel` (Qt) turns those facts into every text the page shows and runs its
actions through the 19a store (`startJourney`, `pauseJourney`, `resumeJourney`, `deleteJourney`). `JourneysPage.qml`
switches between the list, a journey's page and the New Journey / Edit legs form. QML only displays. No migration.

**Tech Stack:** C++20 (MSVC), SQLite through the sqlite3 C API, GoogleTest, Qt 6 / QML (Basic style).

**Spec:** `docs/journeys.md` ("Lifecycle", "Flying a leg", "Measurements, per leg", "Screens": a journey's page),
D-307, D-308, D-310, D-311, D-313 in `docs/decisions.md`, and the mockup `docs/mockups/m19-journeys.html` (v4,
screen 2).

## Findings and Claude's calls (D-314; Dave approved them on 2026-12-02 with two changes)

**Dave's answers (2026-12-02):** every call below approved, except: **gates at both ends** on a flown leg's line
(the departure spot is stored after all: `flight.origin_parking`, D-148), and **a journey line in Live's header**
(Task 6).

- **19a and 19b built everything the actions need** (`startJourney`, `pauseJourney`, `resumeJourney`, `deleteJourney`,
  `shipsThatCanFly`, `updateJourney`, `journeyMeasurements`, `JourneysPage.editLegs(id)`). 19c adds the page and the
  facts it reads; it changes no rule.
- **Buttons by state** (Claude's call): *Planned*: Edit legs, Delete, **Start**. *Flying*: Edit legs, Pause, Delete,
  **Continue Journey**; while its next leg is planned, Pause and Delete are hidden (the store refuses them) and the
  main button is **Your flight** (opens Live, where the planned flight is). *Paused*: Edit legs, Delete, **Resume**.
  *Complete*: Delete only. **Edit legs is hidden on a complete journey** (D-313 left it to 19c): every leg is flown and
  locked, and adding a leg would undo "complete"; a different loop is a new journey.
- **Start and Resume pick the ship on the page** (Claude's call): the main button opens a choice row, one button per
  ship from `shipsThatCanFly` ("Ship 4 at KBOS"); picking one attaches it and the page shows Continue Journey. It does
  not open the dispatch form in the same click, so Dave can attach a ship and fly another day. With no ship, the row
  says why per ship of the layout (below).
- **Delete asks first** in place, as the aircraft screen's Return does: "Delete Around the World?" and "Its 13 flown
  legs stay in Flights and Money. Ship 4 stays parked at RCTP." Then back to the list.
- **The fold rule** (left to the builder by `docs/journeys.md`): rows are grouped (a chain is its first leg plus the
  connecting legs after it; any other leg is a group of one). The run of all-flown groups right before the next leg's
  group, in leg order, folds all but its last 2 groups into one row, "▸ Legs 1–10 flown · show", when that run has
  more than 3 groups. Planned and complete journeys don't fold. "show" unfolds until the page is opened again. (The
  mockup's "incl. Boston → Dublin via …" in the fold row is left out.)
- **The page opens on** the next leg (flying, paused); "Whole journey" when planned or complete.
- **A flown leg's sub line** (Dave: gates at both ends): "XLY 1205 · WSSS → VHHH · 1,390 nm · FL370 · Gate 23 → Gate
  N12": the cruise level only when the flight has a plan row; the spots from `origin_parking` and `arrival_parking`,
  "from Gate 23" or "to Gate N12" when only one was named, nothing when neither was.
  The map is the Flights page's `RouteMap` with the leg's flight's altitude runs (`FlightListModel.trackRuns`), with
  tiles when there's a CARTO key, as on Flights.
- **A flown leg's money** is the settled ledger lines grouped as the mockup groups them: fares ("Fares (160
  passengers)": every `*_fares` line), "Cargo 7,400 lb" (`cargo`), any other income by its label, "Fuel" (`fuel`),
  "Crew, fees, lease" (every other cost), "Profit" (the flight's total). A leg to fly groups its preview the same way,
  with "Fuel: once SimBrief plans it" and "Profit before fuel".
- **A leg to fly's preview** (`docs/journeys.md`: "the load, the estimated block time, the ground time type, and the
  money preview at full load") is priced with the ship on the journey when there is one, else the layout with the
  type's lease rate from the aircraft file (`CatalogType::hourlyLeaseCents`, the rate a new lease would copy). A
  connecting leg's load is its chain start's flight as flown when that leg is flown, else full load. A layout with no
  SimBrief profile has no limits, so no preview: "Add the layout's SimBrief profile to see the money."
- **The demo's flown legs get phases, GSX services (one left out, so ESTIMATED shows) and money lines** in its scratch
  copy, so `--demo --grab` shows a real panel (D-310's demo flights had none). Never Dave's airline (D-226).
- **`--journey <name>`** opens that journey's page at startup (with `--grab`, to check it by eye), like `--new-journey`.
- **A journey line in Live's header** (Dave; `docs/journeys.md` left the form to the builder: "a line in the header
  is enough"): "Around the World · leg 14 of 32" in `Theme.journey` under the cities, while the planned or flying
  flight is a journey leg, and in a replay of a flown leg. Nothing when it's a free flight.

## Global Constraints

- States and their ship (D-307): Planned (no leg flown, no ship), Flying (a ship on it), Paused (a leg flown, no ship),
  Complete (every leg flown). Derived, never stored.
- Start: a ship of the layout, in the fleet, delivered, on no journey, with no planned flight, parked at the origin of
  a leg that isn't connecting. Resume: the same, parked at the next leg's origin (`shipsThatCanFly`).
- No Pause and no Delete while a leg is planned (19a's store refuses; the page hides them).
- Delete keeps the flights, their money and the ship where it's parked (D-307).
- Full load: every seat of every cabin; belly cargo to the hold space and payload left; freighters to the cargo limit;
  executive a VIP flight with every seat; a connecting leg carries its chain start's load as flown (D-307, D-308).
- Estimated block time before a plan: distance ÷ cruise speed + 30 min (`estimatedBlockHours`, D-104).
- Ground services shown per `docs/journeys.md` "Measurements, per leg": a connecting leg shows only catering and
  refuelling; filled gaps marked ESTIMATED.
- Money lines are multiples of $5 (D-080); this page only reads them (history is facts, D-078).
- Pill texts and colours as the list's (`JourneyListModel::pillText`, `Theme.journey`, `Theme.rotation`, `Theme.warn`,
  `Theme.textSecondary`).
- QML only displays: every text comes from C++ with a test. `pragma ComponentBehavior: Bound`, `required` properties,
  the GPL header and `import BlockTime` in every QML file; no continuous animation. Every colour and size in
  `Theme.qml`. Designed for a maximized 1920×1080 window (D-248).
- No warnings at `/W4 /permissive- /utf-8`; `x64-debug` and `x64-release` build and pass `ctest`; qmllint reports only
  ReplayBar's old info line. Dave runs the release build.
- Version **0.28.0**.

## Review Focus

1. **A connecting leg whose chain start flew a SimBrief-cut load:** its preview must carry the cut passengers and
   cargo, not a full load. Test in Task 1 (`JourneyPage.ConnectingPreviewCarriesFlownLoad`).
2. **A journey started mid-loop and wrapped** (9 legs, started at leg 4, legs 4–9 flown, next leg 1): no fold (nothing
   flown before leg 1), legs 4–9 show as flown after the next leg, the page opens on leg 1. Test in Task 3
   (`JourneyPageModel.WrappedStartDoesNotFold`).
3. **The next leg planned:** Pause and Delete hidden, the main button "Your flight"; a stale click on Pause shows the
   store's refusal in `message`, nothing changes. Test in Task 4 (`JourneyPageModel.PlannedLegHidesPauseAndDelete`).
4. **A flown leg with nothing extra stored** (no plan row, no gates, no track, no money lines: older or demo flights):
   the sub line leaves FL and the gates out, the money shows only "Profit $0", nothing throws. Test in Task 4
   (`JourneyPageModel.BareFlownLeg`).
5. **Start with no ship that can:** the choice row explains each ship of the layout ("Ship 4 is at KSEA", "Ship 6 is
   on Demo North Atlantic", "Ship 7 has a planned flight", "Ship 8 is awaiting delivery"), or "No 737-800 Premium in
   the fleet: lease one on Fleet." Test in Task 4 (`JourneyPageModel.NoShipExplained`).

---

### Task 1: A journey's page facts (core)

**Files:**
- Create: `src/journey_page.h`, `src/journey_page.cpp`, `tests/journey_page_test.cpp`
- Modify: `src/journey_store.h`, `src/journey_store.cpp` (`JourneyLegView::logFlightId`; `nextLegPlan` uses
  `journeyLegLoads`), `src/planned_flight.h`, `src/planned_flight.cpp` (`layoutFlightAirplane`),
  `src/airline_queries.h`, `src/airline_queries.cpp` (`flightByLogId`), `src/airline_session.h`,
  `src/airline_session.cpp`, `CMakeLists.txt`

**Interfaces:**
- Consumes: `loadJourney`, `shipsThatCanFly`, `measureJourney`, `JourneyView` (`journey_store.h`,
  `journey_measure.h`); `loadFlightAirplane`, `FlightAirplane` (`planned_flight.h`); `fullLoads` (`loads.h`);
  `pricePreview`, `estimatedBlockHours`, `PriceInput` (`pricing.h`); `flightPlanFacts`, `PlanFacts`
  (`flight_summary.h`); `listFlights`'s `FlightView`; `Catalog`, `CatalogType::hourlyLeaseCents`, `groundMin`.
- Produces:
  ```cpp
  // journey_store.h: JourneyLegView gains
  std::string logFlightId;  // its settled flight's, once flown ("" otherwise)

  // planned_flight.h: a layout flown by no ship in particular (a journey leg's preview). airplaneId 0, origin empty,
  // the given lease rate. nullopt when the layout is unknown or has no SimBrief profile.
  std::optional<FlightAirplane> layoutFlightAirplane(db::Database& db, std::string_view layoutName,
                                                     Cents hourlyLeaseCents);

  // airline_queries.h: FlightView gains
  std::string originParking;  // "Gate 23"; "" when none was named (D-148), as arrivalParking
  // and one settled flight as listFlights reads it; nullopt if there's none.
  std::optional<FlightView> flightByLogId(db::Database& db, std::string_view logFlightId);

  // journey_store.h: a leg's load as Continue Journey fills it in (factored out of nextLegPlan, which now calls it).
  // Full load by role, or a connecting leg's chain start's flight's load as flown. nullopt (with `error`) when a
  // connecting leg's chain start isn't flown and `fullIfUnflown` is false; with it true that case is full load.
  // `carriedFromLeg` gets the chain start's index for a connecting leg.
  std::optional<LoadRoll> journeyLegLoads(db::Database& db, const FlightAirplane& airplane, const JourneyView& journey,
                                          std::size_t legIndex, bool fullIfUnflown, std::size_t* carriedFromLeg,
                                          std::string* error);

  // journey_page.h
  struct FlownLeg {
      LegMeasurement measured;
      FlightView flight;
      std::optional<PlanFacts> plan;
      std::string shipLabel;  // "Ship 4"
  };
  struct LegToFly {
      FlightKind kind = FlightKind::Passenger;
      LoadRoll loads;
      std::optional<std::size_t> carriedFromLeg;  // a connecting leg: its chain start
      bool carriedAsFlown = false;                // that leg is flown, so the load is its flight's
      double estimatedBlockHours = 0;
      std::optional<Preview> money;               // nullopt: the layout has no SimBrief profile
  };
  struct LayoutShip {
      std::int64_t airplaneId = 0;
      std::string label, airportIcao, journeyName;  // journeyName "" when on none
      bool plannedFlight = false, awaitingDelivery = false;
  };
  struct JourneyPageFacts {
      JourneyView journey;
      std::vector<std::optional<FlownLeg>> flown;  // per leg, by seq
      std::vector<std::optional<LegToFly>> toFly;  // per leg, by seq
      std::vector<LayoutShip> canFly;              // shipsThatCanFly, labelled
      std::vector<LayoutShip> layoutShips;         // every ship of the layout in the fleet, by number
      std::string role;                            // the type's: "airliner", "executive", "freighter"
      int seatsInstalled = 0;
  };
  // nullopt if the journey doesn't exist. Reads only.
  std::optional<JourneyPageFacts> journeyPageFacts(db::Database& db, const Catalog& catalog, const Rates& rates,
                                                   std::int64_t journeyId);

  // AirlineSession
  std::optional<JourneyPageFacts> journeyPage(std::int64_t journeyId);  // with its catalog and rates
  ```

- [ ] **Step 1: Write the failing tests** in `journey_page_test.cpp` (test airline with `addJourneyAirports`, a
  737-800 Premium with a profile; flown legs made with the settle helpers from `journey_settle_test.cpp`):
  - `JourneyPage.FlownLegHasItsFlight`: a 4-leg journey with legs 1–2 flown (leg 1 settled with origin parking "Gate
    23" and arrival parking "Gate N12") → `flown[0]` and `flown[1]` set with `flight.logFlightId` equal to the legs'
    `logFlightId`, `measured.blockS` the flight's, `flown[0]->flight.originParking == "Gate 23"` and
    `arrivalParking == "Gate N12"`; `flown[2]`, `flown[3]`
    unset; `toFly[2]`, `toFly[3]` set; `toFly[0]` unset.
  - `JourneyPage.PreviewAtFullLoad`: a planned journey → `toFly[0]->loads` equals `fullLoads` of the layout;
    `estimatedBlockHours == estimatedBlockHours(leg distance, cruise speed)`; `money` has a fares line and no fuel
    line, `fuelIncluded` false; its lease line uses the type's `hourlyLeaseCents`.
  - `JourneyPage.PreviewUsesTheShipOnIt`: flying with a ship whose `hourly_lease_cents` differs from the type's → the
    lease line is the ship's.
  - `JourneyPage.ConnectingPreviewCarriesFlownLoad`: leg 1 flown with 150 of 160 passengers and 5,000 lb of cargo
    (a SimBrief cut), leg 2 connecting → `toFly[1]->carriedFromLeg == 0`, `carriedAsFlown`, loads 150 passengers and
    5,000 lb.
  - `JourneyPage.ConnectingPreviewBeforeChainStartFlown`: leg 2 connecting, nothing flown → full load,
    `carriedFromLeg == 0`, not `carriedAsFlown`.
  - `JourneyPage.NoProfileNoMoney`: a layout with no SimBrief profile → `toFly[0]` set, `money` nullopt.
  - `JourneyPage.LayoutShips`: ships of the layout at KBOS (free), KSEA (free), one on another journey, one with a
    planned flight → `canFly` holds the KBOS one (a leg starts there); `layoutShips` all four with their flags.
  - `JourneyStore.NextLegPlanUnchanged`: 19a's `nextLegPlan` tests still pass after the refactor (no new test; run
    them).
- [ ] **Step 2: Run** `ctest --preset x64-debug -R "JourneyPage|JourneyStore|JourneySettle"` → the new tests fail.
- [ ] **Step 3: Implement.** `journeyLegLoads` takes `nextLegPlan`'s load code as it is. `journeyPageFacts`: one
  `loadJourney`, one `measureJourney` (with the type's `groundMin`), a `flightByLogId` and `flightPlanFacts` per
  flown leg; for each unflown leg a `PriceInput` built as `FlightDraft::preview` builds it (no plan: estimate, no
  fuel) from the ship on it (`loadFlightAirplane`) or `layoutFlightAirplane`, kind by role (airliner Passenger,
  executive Vip, freighter Cargo).
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "A journey's page facts: flown legs' flights, legs to fly at full load, ships (D-307, D-314)".

### Task 2: A demo journey worth looking at

**Files:**
- Modify: `src/demo_journeys.cpp`, `src/demo_journeys.h` (comment), `tests/qt_models_test.cpp`

**Interfaces:**
- Consumes: Task 1's `journeyPageFacts`.
- Produces: the demo's made-up flown flights with `flight_phase` rows (taxi_out, takeoff, landing, taxi_in, arrived),
  `flight_service` rows for catering, refuelling, boarding and deboarding (Demo North Atlantic's leg 2 without
  catering), fuel out and on record, and posted money lines (fares, cargo, fuel, pilots, landing fee) through the same
  posting call settling uses, multiples of $5.

- [ ] **Step 1: Write the failing test** `DemoJourneys.FlownLegsMeasured`: after `seedDemoJourneys`, Demo
  North Atlantic's `flown[0]->measured` has `blockS`, `taxiOutS`, `airborneS` > 0, `flight.totalCents != 0`; leg 2's
  `catering.estimated` is true and its `refuelling.estimated` false.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R DemoJourneys` → fails.
- [ ] **Step 3: Implement** in `seedDemoJourneys` (scratch copy only, D-226).
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "Demo journeys: phases, services and money on their flown legs (D-314)".

### Task 3: The page model — header, tiles and the leg list

**Files:**
- Create: `src/journey_page_model.h`, `src/journey_page_model.cpp`
- Modify: `tests/qt_models_test.cpp`, `CMakeLists.txt`

**Interfaces:**
- Consumes: `JourneyPageFacts` (Task 1); `JourneyListModel::pillText`, `stateName`, `mapLegs`, `progressText`,
  `whereText` (static, reused); `formatMoneyShort`, `formatNumber`, `durationText`.
- Produces (`JourneyPageModel : QObject`, `QML_ELEMENT`, `QML_UNCREATABLE`):
  - Constructor: `JourneyPageModel(std::function<std::optional<blocktime::JourneyPageFacts>(std::int64_t)> load,
    Actions actions, QString airlineIcao, QObject* parent = nullptr)` (the code goes in front of flight numbers,
    "XLY 1205") where `Actions` holds four `std::function`s for start, resume
    (`bool(std::int64_t journeyId, std::int64_t airplaneId, std::string* error)`), pause and delete
    (`bool(std::int64_t journeyId, std::string* error)`), so tests can use a bare database (Task 4 uses them).
  - `Q_INVOKABLE bool open(qint64 journeyId); void reload(); void select(int row); void unfold();`
  - Properties (`NOTIFY changed`): `journeyId`, `name`, `startIcao`, `startCity`, `journeyState`, `pillText`,
    `layoutText` ("737-800 Premium · 160 seats, always full"; executive "BBJ2 · 19 seats, VIP"; freighter "777F ·
    full cargo"), `legsText` ("13 / 32"), `blockText` (flown legs' block, "27:40"; "0:00" with none), `profitText`
    (flown legs' flights' total, `formatMoneyShort`), `profitNegative`, `rows`, `selectedRow`.
  - `rows`: a list of `{kind, …}` in display order: `{kind: "whole"}` first; `{kind: "fold", text: "▸ Legs 1–10
    flown · show"}`; `{kind: "chain", text: "CONNECTING · KBOS → EIDW via CYYR, BIKF"}` before a chain's legs;
    `{kind: "leg", leg (0-based), seq, route: "WSSS → VHHH", connecting, inChain, state: "flown"|"next"|"todo",
    sub: "Flown · 3:26 · 1,390 nm" | "Next · ~3:40 · 1,190 nm" | "Planned · ~3:40 · 1,190 nm" | "~3:40 · 860 nm",
    money: "+$8.2k" | "−$1.1k" | "", moneyNegative}`.

- [ ] **Step 1: Write the failing tests** (facts built by hand, so no database):
  - `JourneyPageModel.HeaderAndTiles`: flying, 2 of 4 legs flown (block 3:26 and 2:10, totals $8,200 and −$300) →
    `pillText == "Flying · Ship 4"`, `legsText == "2 / 4"`, `blockText == "5:36"`, `profitText == "$7.9k"` (as
    `formatMoneyShort` gives it), `layoutText == "737-800 Premium · 160 seats, always full"`.
  - `JourneyPageModel.RowsWithChain`: legs 1–4, leg 3 connecting → rows `whole`, leg 1, `chain` "CONNECTING · X → Z
    via Y", leg 2 and leg 3 with `inChain`, leg 4; leg 3 `connecting`.
  - `JourneyPageModel.FoldsEarlyFlownLegs`: 32 legs, legs 1–13 flown, leg 14 next, no chains → one `fold` row "▸ Legs
    1–11 flown · show", then legs 12, 13 (flown), 14 (`next`); `unfold()` → no fold row, 32 leg rows.
  - `JourneyPageModel.FoldKeepsChainsWhole`: legs 1–10 flown with 2–3 a chain → the fold covers whole groups only.
  - `JourneyPageModel.WrappedStartDoesNotFold`: 9 legs, started at leg 4, legs 4–9 flown, next leg 1 → no fold; leg 1
    `next`; legs 4–9 `flown`; `selectedRow` is leg 1's row.
  - `JourneyPageModel.OpensOnWholeWhenPlannedOrComplete`: `selectedRow == 0` for both.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R JourneyPageModel` → fail.
- [ ] **Step 3: Implement** the model's header and rows (the fold rule in Findings).
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "A journey's page model: header, tiles and the leg list (D-307, D-314)".

### Task 4: The page model — the selected leg and the actions

**Files:**
- Modify: `src/journey_page_model.h`, `src/journey_page_model.cpp`, `tests/qt_models_test.cpp`

**Interfaces:**
- Consumes: Task 3's model; `JourneyPageFacts`.
- Produces (on `JourneyPageModel`):
  - `detail` (`QVariantMap`, `NOTIFY changed`), by the selected row's kind:
    - `whole`: `{kind: "whole", mapLegs, progress: "13 of 32 legs · 11,770 of 22,125 nm", where}`.
    - flown: `{kind: "flown", eyebrow: "LEG 12 OF 32 · FLOWN 26 NOV · SHIP 4", title: "Singapore → Hong Kong", sub:
      "XLY 1205 · WSSS → VHHH · 1,390 nm · FL370 · Gate 23 → Gate N12", logFlightId, times: [{k, v}] (Block, Taxi out / in "14
      / 9 min", Airborne, Fuel used "15,840 lb"), ground: [{k, v, estimated}] ("Deboarding (leg 11)", Catering,
      Refuelling, Boarding; only Catering and Refuelling on a connecting leg; "21 min"), money: [{k, v, negative,
      bold}] (the groups in Findings, Profit last and bold)}`.
    - to fly: `{kind: "toFly", eyebrow: "LEG 14 OF 32 · NEXT" | "· PLANNED" | "· TO FLY", title, sub: "XLY 1227 ·
      RCTP → RJTT · 1,190 nm", load: [{k, v}] ("Business" "16 passengers", "Economy" "144 passengers", "Cargo" "7,400
      lb"), loadNote: "Carried from KBOS: leg 1's load as flown" | "Carried from KBOS: leg 1's full load" | "", block:
      "~3:40", ground: "Full turnaround before it: deboarding, catering, refuelling, boarding" | "Connecting stop:
      catering and refuelling only", money: [...] or [], moneyNote: "Fuel: once SimBrief plans it" | "Add the
      layout's SimBrief profile to see the money."}`.
  - Buttons (`NOTIFY changed`): `canEdit`, `canDelete`, `canPause`, `mainAction` (`"start"`, `"continue"`,
    `"yourFlight"`, `"resume"`, `""`), `mainText` ("Start", "Continue Journey", "Your flight", "Resume").
  - The ship choice: `choosing` (bool), `shipChoices` ([{airplaneId, text: "Ship 4 at KBOS"}]), `noShipText`;
    `Q_INVOKABLE void chooseShip(); void cancelChoice(); bool pickShip(qint64 airplaneId);` (start or resume by
    state).
  - Delete: `confirmingDelete`, `deleteQuestion` ("Delete Around the World?"), `deleteText` ("Its 13 flown legs stay
    in Flights and Money. Ship 4 stays parked at RCTP." — the second sentence only with a ship; "Nothing has been
    flown." with no flown leg); `Q_INVOKABLE void askDelete(); void cancelDelete(); bool confirmDelete(); bool
    pause();`
  - `message` (a refusal from the store, cleared on the next action); signals `journeyChanged()` (after any action
    that wrote, so the app refreshes the list and Fleet) and `deleted()`.

- [ ] **Step 1: Write the failing tests:**
  - `JourneyPageModel.FlownLegDetail`: select a flown leg with a plan (FL370), gates "Gate 23" and "Gate N12", a
    missing catering → `sub` ends "· FL370 · Gate 23 → Gate N12"; with only the arrival gate it ends "· FL370 · to
    Gate N12", with only the departure gate "· FL370 · from Gate 23"; `ground` has "Deboarding (leg 11)" first and Catering `estimated`; `money` ends
    with `{k: "Profit", bold: true}`; fares grouped as "Fares (160 passengers)".
  - `JourneyPageModel.BareFlownLeg`: no plan, no gates, no money lines → `sub == "XLY 1201 · KBOS → CYYR · 790 nm"`;
    `money == [{Profit, "$0"}]`.
  - `JourneyPageModel.ConnectingLegDetail`: a connecting leg to fly whose chain start is flown → `loadNote ==
    "Carried from KBOS: leg 1's load as flown"`, `ground == "Connecting stop: catering and refuelling only"`; a flown
    connecting leg's `ground` has only Catering and Refuelling.
  - `JourneyPageModel.ButtonsByState`: planned → `mainText == "Start"`, `canEdit`, `canDelete`, not `canPause`;
    flying → "Continue Journey", `canPause`; paused → "Resume"; complete → `mainAction == ""`, not `canEdit`,
    `canDelete`.
  - `JourneyPageModel.PlannedLegHidesPauseAndDelete`: next leg `planned` → `mainText == "Your flight"`, not
    `canPause`, not `canDelete`; `pause()` with an action that refuses ("Cancel the planned flight XLY 1205 first.")
    → false, `message` is that text, `journeyChanged` not emitted.
  - `JourneyPageModel.StartPicksAShip`: `chooseShip()` → `choosing`, `shipChoices == [{4, "Ship 4 at KBOS"}]`;
    `pickShip(4)` → the start action called with (journey, 4), `journeyChanged` emitted, `choosing` false.
  - `JourneyPageModel.NoShipExplained`: no `canFly` ships, four layout ships → `noShipText == "No 737-800 Premium
    can start it here: Ship 4 is at KSEA, Ship 6 is on Demo North Atlantic, Ship 7 has a planned flight, Ship 8 is
    awaiting delivery."` (a paused journey says "resume it at KBOI"); no layout ships → "No 737-800 Premium in the
    fleet: lease one on Fleet."
  - `JourneyPageModel.DeleteAsksFirst`: `askDelete()` → `deleteQuestion`, `deleteText` as above; `confirmDelete()` →
    the delete action called, `deleted` emitted.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R JourneyPageModel` → the new tests fail.
- [ ] **Step 3: Implement** the detail maps, button flags and actions; every action reloads the facts after a write.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass.
- [ ] **Step 5: Commit** "A journey's page model: the selected leg, Start, Pause, Resume and Delete (D-307, D-314)".

### Task 5: The journey's page, its wiring and `--journey`

**Files:**
- Create: `qml/JourneyPage.qml`, `qml/JourneyLegList.qml`, `qml/JourneyLegPanel.qml`
- Modify: `qml/JourneysPage.qml` (a view: list, journey, form), `qml/JourneyCard.qml` (clickable), `qml/LoopMap.qml`
  (if it needs a size property for the large map), `qml/FlightsPage.qml` (`function select(logFlightId)`),
  `qml/Main.qml`, `qml/Theme.qml`, `src/app_main.cpp`, `CMakeLists.txt`, `README.md` (`--journey`)

**Interfaces:**
- Consumes: `JourneyPageModel` (Tasks 3–4); `FlightListModel.rowOf`, `trackRuns`; `RouteMap`; `LoopMap`;
  `StatTile`, `PrimaryButton`, `SecondaryButton`; `JourneysPage.editLegs(id)` (19b); `DispatchModel.openForJourneyLeg`
  (19a).
- Produces: `JourneysPage { required property JourneyListModel journeys; required property NewJourneyModel
  newJourney; required property JourneyPageModel journey; required property FlightListModel flights; signal
  continueJourneyRequested(int airplaneId); signal yourFlightRequested(); signal openFlightRequested(string
  logFlightId) }`; the `--journey <name>` start-up flag, with `--leg <n>` to open on leg n instead.

- [ ] **Step 1: Implement** the page per the mockup's screen 2: "‹ Journeys", the name, start badge and pill, the
  layout line; the tiles (Legs, Block, Profit in `Theme.good`, `Theme.bad` when negative); Edit legs, Pause, Delete
  (`SecondaryButton`) and the main button (`PrimaryButton`) by the model's flags; the ship choice row and the delete
  confirmation in place of the buttons when open; `message` in `Theme.bad` under them. Left: `JourneyLegList`
  (330 px, scrolling; rows by `kind`; next `Theme.journeySurface` with the journey edge, selected `Theme.surfaceRaised`
  with the accent edge; chains under an amber heading with an amber left line; CONN tags). Right: `JourneyLegPanel`
  by `detail.kind` (whole: the large `LoopMap` and the progress; flown: `RouteMap` with the flight's runs, eyebrow,
  title, sub, Times and Ground before it on the left, Money and "Open in Flights ›" on the right, ESTIMATED in
  `Theme.warn`; to fly: the load, block, ground and money, no map). Cards on the list open the page; Edit legs opens
  the form and its save or Cancel comes back to the page; Delete returns to the list.
  In `Main.qml`: Continue Journey → `dispatch.openForJourneyLeg(airplaneId)` and Live, as Fleet does; Your flight →
  Live; Open in Flights → the Flights page and `FlightsPage.select(logFlightId)`. In `app_main.cpp`: the model (load
  through `AirlineSession::journeyPage`, actions through the store with `airlineIcao()`), and on `journeyChanged`,
  `deleted` and New Journey's `saved` reset the journeys list and Fleet, as a save does today. `--journey <name>`
  opens Journeys on that journey's page (by name, ignoring case); `--leg <n>` selects leg n's row. All new sizes in `Theme.qml`.
- [ ] **Step 2: Run** `ctest --preset x64-debug` → pass; `cmake --build --preset x64-debug --target
  blocktime-app_qmllint` → only ReplayBar's info line.
- [ ] **Step 3: Check by eye:** `BlockTime.exe --demo --page 3 --journey "Demo North Atlantic" --grab %TEMP%\jp.png`
  (the next leg selected: preview), the same with `--leg 2` (a flown leg with an ESTIMATED catering), `--journey "Demo
  Rockies"` (paused: Resume) and `--journey "Demo Pacific"` (complete: Whole journey, Delete only), against the mockup's screen 2.
- [ ] **Step 4: Commit** "A journey's page: legs, the selected leg, and Start, Continue, Pause, Resume, Edit legs and
  Delete (D-307, D-314)".

### Task 6: The journey line in Live's header

**Files:**
- Modify: `src/planned_flight.h`, `src/planned_flight.cpp` (`currentPlannedFlight`, `flownFlightView`),
  `src/dashboard_header.h`, `src/dashboard_header.cpp`, `qml/FlightHeader.qml`, `src/app_main.cpp` (`--demo`'s
  made-up flight), `tests/journey_page_test.cpp`, `tests/qt_models_test.cpp`

**Interfaces:**
- Consumes: `planned_flight_journey_leg` (a planned flight's leg) and `journey_leg_flight` (a flown flight's leg), from
  19a.
- Produces:
  ```cpp
  // planned_flight.h
  struct JourneyLegRef {
      std::string journeyName;
      int legNumber = 0, legCount = 0;
  };
  // PlannedFlightView gains (set by currentPlannedFlight from its planned leg, by flownFlightView from its flown leg):
  std::optional<JourneyLegRef> journeyLeg;
  // DashboardHeader
  Q_PROPERTY(QString journeyText READ journeyText NOTIFY changed)  // "Around the World · leg 14 of 32"; "" otherwise
  ```

- [ ] **Step 1: Write the failing tests:**
  - `JourneyPage.PlannedFlightKnowsItsLeg` (`journey_page_test.cpp`): a journey leg planned through `nextLegPlan` and
    `createPlannedFlight` → `currentPlannedFlight(db)->journeyLeg` is `{name, 3, 4}`; a free planned flight →
    nullopt.
  - `JourneyPage.FlownFlightKnowsItsLeg`: the leg settled → `flownFlightView(db, logFlightId)->journeyLeg` the same; a
    free flight's → nullopt; a deleted journey's flight → nullopt (its flight stays).
  - `DashboardHeader.JourneyText` (`qt_models_test.cpp`): a flight source whose view has `journeyLeg {"Around the
    World", 14, 32}` → `journeyText == "Around the World · leg 14 of 32"`; none → `""`.
- [ ] **Step 2: Run** `ctest --preset x64-debug -R "FlightKnowsItsLeg|JourneyText"` → fail.
- [ ] **Step 3: Implement:** the two loaders read the link with the journey's name, the leg's `seq` and the journey's
  leg count; `DashboardHeader::journeyText` from `live().flight()`; in `FlightHeader.qml` a line under the cities in
  `Theme.journey`, visible when not empty (in the collapsed header too, if it fits; else only expanded). `--demo`'s
  made-up planned flight gets `journeyLeg {"Demo North Atlantic", 3, 4}` so the line can be looked at.
- [ ] **Step 4: Run** `ctest --preset x64-debug` → all pass; `BlockTime.exe --demo --grab %TEMP%\live.png` → the line
  under the cities, checked by eye.
- [ ] **Step 5: Commit** "Live's header names the journey leg being flown (D-307, D-314)".

### Task 7: Docs, version, review and release build

**Files:**
- Modify: `CMakeLists.txt` (0.28.0), `docs/journeys.md` ("As built in 19c"), `docs/roadmap.md` (19c and milestone 19
  done), `docs/decisions.md` (D-314 updated with anything decided while building), `docs/progress.md`, `README.md`

- [ ] **Step 1:** Version 0.28.0; docs as listed; the README's `--journey` line.
- [ ] **Step 2:** `superpowers:requesting-code-review` on the milestone's commits, then
  `superpowers:receiving-code-review` for the findings.
- [ ] **Step 3: Verify:** `cmake --build --preset x64-debug` and `x64-release` with no warnings; `ctest` passes on
  both; qmllint only ReplayBar's info line; release `--demo --grab` of the three journey pages checked by eye.
- [ ] **Step 4:** Progress entry with "on your next flight you should see": open a journey from its card; Start with a
  ship at a leg's origin; Continue Journey opens the form with the leg fixed (19a); after block in, the page shows the
  leg flown with its map, gates at both ends, times, ground services and money, and opens on the next leg; Live's
  header shows "<journey> · leg N of M" from planning to block in; Pause, Resume and Delete do
  what they say. This is the first real journey flight, so 19a's unverified items (Fleet card border and Continue
  Journey, the form's journey line, a SimBrief passenger cut's line, Live's "leg N of M flown" notice) go in the same
  list.
- [ ] **Step 5: Commit** "0.28.0: milestone 19c, a journey's page (D-314)" and push `main` (D-121).
