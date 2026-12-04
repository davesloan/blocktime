# Journeys: rotations in the making (milestones 19a–19c)

Designed with Dave on 2026-12-01 (milestone 19's brainstorm). Supersedes the Journeys part of design.md §16 (D-144,
D-298, D-303). Mockups: `docs/mockups/m19-journeys.html` (the version Dave approved, v4).

## Intent

A journey and a rotation are **the same object in two states** (Dave, 2026-12-01). A journey is a loop of legs in one
layout that Dave plans in full and then flies himself, a leg at a time, at full load. Flying it measures everything a
background flight on that loop will need: block, taxi and airborne times, fuel, distance, and each GSX service on the
ground. When every leg has been flown the journey is **complete**, and later (the background-flying milestone) it can
be assigned to inactive ships of its layout as a **rotation**.

Full loads on every leg give **worst-case** times and fuel, so background legs, which roll lighter loads, never run
late or short (Dave). Journeys also group a series of flights into one trip, like around the world, with a map that
records it.

## Goals

- **Plan a journey in full:** a name, a layout, a start-and-end airport and the legs in order. Rules: **at least 4
  legs**, **at least 2,000 nm** in total (great-circle), and the last leg **ends back at the start**. A leg can come
  back through an airport already visited (KSAN–KSLC–KABQ–KSLC–KSAN is fine).
- **Connecting legs**, marked when planning: the load stays the same as the previous leg's, and only catering and
  refuelling happen between them, not deboarding and boarding. For fuel stops (KBOS → CYYR → BIKF → EIDW: the last
  three are a connecting chain). The first leg can't be connecting.
- **Fly it a leg at a time** with one ship of the layout, at full load. Days or weeks between legs are fine. It can
  be **started at any leg's origin**, not only the start airport (Dave): it's a loop, so it carries on round, through
  the start airport, back to where it began.
- **Flight numbers** made by BlockTime from a starting number, digits to skip and each leg's direction; fixed, and
  unique across the airline (below).
- **Edit** the legs not flown yet, with the same rules.
- **Pause** and **resume** with any ship of the same layout parked where the journey stopped.
- **Delete** a journey (Dave): its flights stay; the ship stays parked where it is.
- **Every leg's measurements** kept and shown, with gaps in the GSX services filled in and marked as estimated.
- **Screens:** a Journeys sidebar screen (the list), New Journey (also Edit legs), and each journey's page with its
  legs, a flown leg's summary and a leg-to-come's preview. The Fleet card's **Continue Journey**.

## Non-goals

- Assigning a complete journey as a rotation, background flying, catch-up and the Flight Board (the milestones after).
  This design records what they will use (below) but builds none of it.
- Mixed-type journeys (a 737 to Iceland, a 777 onwards). A journey is one layout (Dave). A trip like that is a series
  of free flights.
- Extra money: no bonus, no cost to start (Dave: full loads, hours and the slots they unlock are reward enough).
- Re-measuring a complete journey or averaging several runs of it.

## Anti-goals

- **Changing history.** Flights, their measurements and the ledger are written once. A journey only points at them.
- **A journey leg that isn't a real flight:** every flown leg is an ordinary settled flight with its money, logbook
  hours and slots. Nothing about recording or settling changes beyond knowing which leg it was.
- **Blocking Dave for a GSX hiccup:** a missing service never makes him re-fly a leg.

## Constraints

- The database rules (CLAUDE.md, D-078, D-090): no copied facts, relations as foreign keys, history never updated.
- One planned flight at a time per airplane (`planned_flight.airplane_id UNIQUE`) stays.
- The layout owns seats, holds and limits (D-304): full load means the layout's seats and its cargo limit.
- The MVP is for Dave (D-099): happy path for planning; careful tests for settling and the leg ↔ flight link (money
  and history, D-174).

## Approaches considered

1. **Journeys store the plan; the measurements stay in the flights** (Dave picked this). `journey` and `journey_leg`
   hold the plan; a flown leg points at its settled `flight`, whose `flight_phase`, `flight_service`, fuel and times
   already hold every measurement (D-137). Gaps are worked out when read. Nothing copied.
2. As 1, plus a frozen measurement row per leg written at completion. Rejected for now: it copies facts the flight rows
   already hold, and can't be final until the last leg (gaps are filled from the other legs). If background flying
   ever needs a frozen template, that milestone adds it.
3. Separate journey and rotation tables, copied at completion. Rejected: against "the same object".

## How it works

### Lifecycle

| State | Means | Ship |
|---|---|---|
| **Planned** | No leg flown, no ship | none |
| **Flying** | A ship is on it | one ship of the layout, **On journey** |
| **Paused** | At least one leg flown, no ship | none; the journey waits at the next leg's origin |
| **Complete** | Every leg has its counted flight | none |

The state follows from the data (a ship attached, legs flown); it isn't a stored column.

- **Start** (a planned journey's page): pick an inactive ship of the layout parked at the origin of any leg that
  isn't connecting (a connecting leg's load comes from its chain's first leg, so a chain is entered at its start).
  The journey's first leg to fly is that leg; after the last leg it wraps round to leg 1 and goes on until every leg
  is flown, ending where it began. No planned flight may be pending on the ship. With no ship anywhere suitable, the
  page says which ships of the layout exist and where they are.
- **Next leg:** the first unflown leg after the last flown one, wrapping round. Legs are flown in loop order.
- **On journey:** the ship flies only its journey's next leg. New Flight isn't offered for it; Continue Journey is.
- **Pause** (the journey's page, between legs, never with a leg planned): the ship goes back to Inactive where it is.
- **Resume** (a paused journey's page): pick an inactive ship of the layout parked at the next leg's origin.
- **Complete:** when the last leg settles, the ship is released (Inactive where it parked, which is where the journey
  began).
- **Delete** (any state, with a confirmation; not while a leg is planned: cancel that flight first): the journey, its
  legs and its links to flights go. The flights themselves stay (money, logbook, Flights). The ship becomes Inactive
  where it's parked; Dave free-flies it on or starts another journey from there.

### Flying a leg

**Continue Journey** (Fleet card, and the journey's page) opens New Flight for that ship with the next leg filled in:
the destination fixed and **full load**, nothing rolled:

- **Passenger airliners:** every seat of every cabin; belly cargo always on, to the limit: the hold space left after
  bags, trimmed to max payload (design.md §9 step 5).
- **Freighters:** cargo to the layout's limit.
- **Executive (BBJ2):** a VIP flight with every seat (Claude's call: charter earnings don't depend on the load, so
  only VIP measures anything).
- **A connecting leg:** the previous leg's load as flown: the same passengers per cabin and the cargo of the previous
  leg's settled flight. If SimBrief trims cargo on a leg (D-297), that leg flies the trimmed amount and every later
  leg of the chain carries it.
- **SimBrief's cuts are accepted on journey legs** (Dave): if SimBrief offloads passengers as well as cargo for its
  weight limits (a long, takeoff-weight-limited leg), the import takes its passenger count instead of refusing (today
  only cargo cuts are taken, D-297), shows it on the dispatch report, and later connecting legs of the chain carry
  the reduced load. The leg's numbers are then the worst case that leg can actually carry. Free flights keep D-297.

Everything after that is today's flow (dispatch, SimBrief, block out, settling). Fares, cargo and costs are priced
like any flight, per leg on its own distance. When the flight settles, in the same transaction, it's linked to its
leg.

**A diversion** (the flight parks somewhere other than the leg's destination): the flight settles normally but isn't
linked to the leg; the leg isn't flown. The journey **pauses** at that leg's origin and the ship goes back to Inactive
at the diversion airport. Dave flies it (or another ship of the layout) back to the leg's origin as a free flight and
resumes. (Claude's call: it reuses pausing instead of new rules. Diversions are rare.)

An interrupted flight is already discarded (D-072): nothing to link.

### Flight numbers (Dave, 2026-12-01)

A journey has a **starting flight number** and **last digits to skip** (any of 0–9, none by default). BlockTime numbers
the legs in order, leg 1 first: each leg gets the lowest number **above the previous leg's** (leg 1: the starting
number or above) whose last digit isn't skipped and whose parity matches the leg's direction, like the FAA's cruise
altitude rule (14 CFR 91.159): **odd for a course of 000–179°, even for 180–359°.** The course is the leg's initial
great-circle course, true (Claude's call: BlockTime has no magnetic variation, and true and magnetic differ only for
legs pointing almost due north or south).

Example: start 1200, skip 3 and 9, legs east, east, east, east, east, east, south-west, east, east → 1201, 1205, 1207,
1211, 1215, 1217, 1218, 1221, 1225.

- Numbers can't be typed or changed. They're shown in the New Journey form as soon as a leg is known.
- **Unique across the airline:** no two journey legs share a number, and no ship's free-flight number (or a free
  flight's typed number in New Flight) may be a journey leg's. So two flights with one callsign are never in the air at
  once. Journey leg numbers are **3 or 4 digits, no letters** (Dave): the starting number is 100–9999. A journey that
  would pass 9999, or would collide with a number already in use, can't be created; the form says which leg and why.
  Free flights keep D-102's 1–4 digits (Claude's call; not asked).
- **Editing** renumbers the unflown legs from the last flown leg's number with the same rule; flown legs keep theirs.
- A deleted journey frees its numbers. Settled flights keep the number they flew with (history).

### Editing

**Edit legs** opens the New Journey form with the flown legs locked. Unflown legs can be changed, added, removed and
their connecting tick changed; the rules still apply to the whole loop. A leg that's planned (New Flight done, not yet
flown) is locked too. The layout and the start can't change once a leg is flown.

### Measurements, per leg

From the leg's flight, nothing stored again:

- **Block** (`block_out_at` → `block_in_at`), **taxi out** (`taxi_out` → `takeoff`), **taxi in** (`taxi_in` →
  `arrived`), **airborne** (`takeoff` → the first `landing`), **fuel used**, **fuel added**, the
  **great-circle distance**, the **cargo carried**.
- **Ground services before the leg:** the previous leg's deboarding (after its block in), then this leg's catering,
  refuelling and boarding (`flight_service`). "Previous" is in loop order (leg 1's is the last leg), whenever each was
  flown. A **connecting** leg expects only catering and refuelling.

**Filling a missing service** (shown with ESTIMATED):

- **Boarding, deboarding, catering:** the average of the same service on the journey's other legs that have it (same
  layout, full load, so it's close to the same everywhere).
- **Refuelling:** a rate: the other legs' fuel added ÷ refuelling minutes, averaged, × this leg's fuel added.
- **No leg has it:** a fixed fallback per type, in the aircraft file (new `ground_min` values next to the turnaround
  minutes): **737 family: catering 5, refuelling 5, boarding 10, deboarding 8; 777 family: catering 5, refuelling 8,
  boarding 20, deboarding 10** (Claude's proposal, rounded up from Dave's flights to 2026-12-01: 737s catering 1–3.5,
  refuelling 2–4, boarding 5–9, deboarding 2–7 min; 777-300ER at 352–370 passengers catering 4, refuelling 6–7,
  boarding 18–19, deboarding 5–9 min).
- A service that ran twice on one leg (a refuel GSX stopped and restarted, or a top-up after a new plan) counts its
  total time. None of Dave's flights has one so far.

### What rotations will use (recorded here, built later)

- **Ground time between legs:** a normal stop is deboarding + **the longer of catering and refuelling** + boarding
  (they run at the same time, Dave). A connecting stop is only the longer of catering and refuelling.
- **A connecting chain's cargo limit** is the lowest cargo any leg of the chain carried: the background flight loads
  that at the chain's start and carries it through (Dave's KBOS–CYYR–BIKF–EIDW example: 8,000 then 7,000 lb, so
  7,000 from Boston).
- **Loads** are rolled at a chain's first leg and carried through its connecting legs.
- **Curfew** applies only to a chain's first departure; connecting departures go any time, through the night (Dave).
- D-075's per-leg unlock and averaged leg templates are superseded: a rotation is a complete journey, and its legs'
  numbers are that journey's.

### Data (approach 1; the plan settles names and migration number)

- **`journey`**: name (unique), layout (FK), start airport (FK), the ship on it (FK, nullable, unique: one journey
  per ship), the starting flight number and the skipped last digits (a lookup row per skipped digit, or a 10-bit
  mask: the plan picks), created at.
- **`journey_leg`**: journey (FK, `ON DELETE CASCADE`), order, destination airport (FK), connecting (0/1, `CHECK`
  not on the first leg), flight number (`UNIQUE` across all legs; against ships' free-flight numbers it's checked in
  code with a test, since SQLite can't make one index across two tables).
  A leg's origin is the previous leg's destination (the journey's start for the first): not stored.
- **The leg ↔ flight link**: one settled flight per leg, one leg per flight, written in the settle transaction. It
  goes with its leg when a journey is deleted; the flight (`ON DELETE RESTRICT` from the link) never does. Edit legs
  leaves flown legs alone (code, with a test).
- **The planned flight knows its leg** (nullable, unique), so settling and Live know it's a journey leg.
- Validation of the rules (4 legs, 2,000 nm, a closed loop, a connecting first leg) lives in core with tests; the
  schema enforces what it can (order unique per journey, connecting not on leg 1).

## Screens (mockup v4)

- **Journeys** (a new sidebar screen, after Fleet): New Journey, then a card per journey: the name, the start-and-end
  airport badge ("⟲ KBOS Boston"), the layout, a **leg bar** (one segment per leg, width by distance; flown filled,
  the next striped, a connecting chain fused into one block), "13 of 32 legs · 11,770 of 22,125 nm", where the ship
  is and the next leg. On the right a mini map of the loop, with the status under it, the same width, centred:
  FLYING · SHIP 4, COMPLETE · READY FOR ROTATION, PAUSED AT KBOI, PLANNED. Order: flying, paused, planned, complete
  (Claude's call).
- **A journey's page:** the name, start badge and status; tiles Legs, Block, Profit; Edit legs; Continue Journey (or
  Start, Resume, Pause by state). A scrolling **leg list** on the left that opens at the next leg: "Whole journey"
  first (the loop's map), flown legs before the last few folded into one "show" row, each connecting chain grouped
  under an amber heading. On the right the selected leg:
  - **flown:** a mini map of its track coloured by altitude, then times, ground services before it (ESTIMATED marked),
    money, and "Open in Flights" for the replay and debrief;
  - **to fly:** the preview, with no map: the load (from the chain's first leg for a connecting one), the estimated
    block time (distance and cruise speed, D-104), the ground time type, and the money preview at full load.
- **New Journey / Edit legs:** name, layout, start and end (with the ships of that layout parked there); a row per
  leg: #, From (the row above's To), To (typed), the airport's name, the distance, Connecting (a ticked box shows
  "FROM KBOS" under it in amber: where the chain's passengers boarded, D-319). "Close the loop → KBOS"
  adds the last leg. A leg into an airport whose longest runway is under the layout's minimum gets a warning, not a
  block, and so does a leg longer than the type's **range fully loaded** (Dave; a new `max_range_nm` in each aircraft
  file: 737-800 airliner and BCF 2,900 nm, BBJ2 5,500, 777-300ER 7,350, 777F 4,900, 777-200ER 7,000). A
  Starting flight no. and Skip last digits field sit above the rows, and each row shows its flight number. The footer: legs and nm, then one rule per line (✓ / ✕),
  smaller text; Create disabled until all pass.
- **Fleet:** an On journey ship's card has the journey border and ribbon (`Theme.journey`, already there) and
  Continue Journey as its main button.

## As built in 19a (0.26.0, D-309, D-310)

- **Tables** (migration 19, `docs/database.md`): `journey`, `journey_skipped_digit`, `journey_leg`, and two link
  tables, `journey_leg_flight` (a flown leg's settled flight) and `planned_flight_journey_leg` (the planned flight that
  is a leg). `flight` and `planned_flight` are unchanged.
- **Code:** the rules and flight numbers in `src/journey_rules.*`; the store (create, list, start, pause, resume,
  delete, the next leg's plan, settling's link) in `src/journey_store.*`; measurements and gap filling in
  `src/journey_measure.*`; `AirlineSession::journeys()` and `journeyMeasurements(id)`.
- **Settling** (`settleFlight`, one transaction): a flown leg is linked to its flight, and the ship is released after
  the last leg; a diverted leg links nothing and takes the ship off the journey (paused, or planned again if nothing
  was flown). The Live notice says "Around the World: leg 3 of 32 flown.", "... is complete." or "... is paused: the
  flight diverted to KSHT. Fly a 737-800 Premium to KBFI to resume."
- **Refuelling gaps** use minutes per lb (the other legs' refuelling minutes ÷ fuel added, averaged) × this leg's fuel
  added; a leg that added no fuel needs no refuelling (0, not estimated).
- **Screens:** Continue Journey on the Fleet card opens the form with the leg fixed (destination, number, kind and
  loads read-only, the journey line above). Journeys in the sidebar shows only a count until 19b.
- **`--demo`** adds two journeys to its scratch copy (`src/demo_journeys.*`): "Demo North Atlantic" flying with two
  legs flown, and "Demo West" planned.

## As built in 19b (0.27.0, D-311, D-312, D-313)

- **One draft check** (`src/journey_draft.*`): `checkDraft` gives each leg its origin, airport, distance, course,
  flight number, lock and warning ("2,840 nm, past the layout's range"; "Longest runway 4,000 ft, under the layout's
  6,500"; "Not in the airport data"), the rules over the legs as typed, and the refusals (name, layout, numbers,
  locked legs). New Journey's preview, `createJourney` and `updateJourney` all use it. Numbering stops at the first
  leg that isn't in the airport data. Names are compared ignoring case.
- **Edit legs** (`updateJourney`, one transaction): flown legs and the planned one are locked and only re-sequenced;
  the rest are deleted and written again, renumbered in flying order from the leg after the locked run, above every
  locked number. The locked legs must stay one run ("New legs can't go between flown legs: …"). Refusals: a
  locked leg dropped, changed or reordered ("Leg 3 is planned (XLY 1205); it can't change."), the leg before a locked
  one ending elsewhere ("Leg 5 was flown from BIKF, so leg 4 must end there."), the layout, start, starting number or
  skipped digits once a leg is locked, the layout while a ship is on it, and a started ship left with no
  non-connecting leg from where it is. No button yet: 19c's page adds it (`JourneysPage.editLegs(id)` is ready).
- **The Journeys list** (`JourneyListModel`, `JourneyCard.qml`, `LegBar.qml`, `LoopMap.qml`): a card per journey,
  flying, paused, planned, complete. The state's edge colour (none while planned), the name, the "⟲ KBOS Boston"
  badge, the layout; the leg bar (shares by distance; flown filled, the next striped, the rest dark; a connecting leg
  butts onto its chain); "2 of 4 legs · 4,336 of 9,660 nm" (planned "4 legs · 2,918 nm", complete "· 8,515 nm · 21:24
  block" from its legs' measurements); where it stands ("At BIKF Keflavik · next BIKF → EIDW", "Any 737-800 Premium
  at KABQ can resume it", "Can start at KDEN, KSLC or KSEA" or "… any of 4 airports", a complete loop's airports);
  the mini map (longitudes unwrapped leg by leg, no tiles) and the pill. Cards aren't clickable until 19c.
- **New Journey** (`NewJourneyModel`, `NewJourneyPage.qml`): opens in place of the list. The starting number offered
  is the hundred above every journey leg's number (from 1000). A code is applied on Enter or leaving the field. Every
  refusal is a ✕ line under the rules; Create is enabled only when every line passes. In edit mode the locked rows are
  read-only and dimmed, and the layout, start and numbers are fixed once a leg is locked.
- **`--demo`** seeds four journeys, one per state: Demo North Atlantic (flying), Demo Rockies (paused), Demo West
  (planned), Demo Pacific (complete). **`--new-journey`** opens the form at startup (with `--demo`, the mockup's draft).

## As built in 19c (0.28.0, D-314, D-315)

- **The page's facts** (`src/journey_page.*`, `journeyPageFacts`, `AirlineSession::journeyPage`): one read of the
  journey with each flown leg's flight (`flightByLogId`, now with its origin parking), plan facts and measurements;
  each leg to fly at full load, or a connecting leg's chain load as flown (`journeyLegLoads`, shared with Continue
  Journey's `nextLegPlan`), priced with the ship on the journey or the layout at the type's lease rate
  (`layoutFlightAirplane`); a layout with no SimBrief profile shows its seats and no money. The layout's ships, those
  that can start or resume it first.
- **The page** (`JourneyPageModel`, `JourneyPage.qml`, `JourneyLegList.qml`, `JourneyLegPanel.qml`): a card opens it.
  The header (name, badge, pill, layout line), tiles Legs, Block, Profit, and the buttons by state (D-314) on a row
  under them; Start and Resume replace the buttons with one per ship that can ("Ship 4 at KBOS") or the reason none
  can; Delete asks in place ("Delete Around the World?" / "Its 13 flown legs stay in Flights and Money. Ship 4 stays
  parked at RCTP."). The leg list: Whole journey, then legs, a connecting chain under an amber CONNECTING heading
  with an amber line, the next leg in the journey colour, the selected one with the accent edge. Hovering a row
  lights its legs up in white on the whole journey's map, a chain's every leg (D-320). The fold: the run of
  all-flown groups before the next leg's group folds all but its last 2 when it has more than 3 ("▸ Legs 1–11 flown
  · show"; clicking it unfolds). The panel: the loop's map and progress; a flown leg's track (the Flights map),
  "LEG 12 OF 32 · FLOWN 26 NOV · SHIP 4" (block in, local date), "XLY 1205 · WSSS → VHHH · 1,390 nm · FL370 · Gate 23
  → Gate N12", Times, Ground before it (ESTIMATED tags), Money (fares, cargo, other income, fuel, "Crew, fees,
  lease", Profit) and Open in Flights; a leg to fly's load, the carried-load note, the estimate, the ground type and
  the money "before fuel". The page reads its journey again after a settle, a save and when Journeys is shown.
- **Live's header** shows "Around the World · leg 14 of 32" under the cities in the journey colour, for a planned or
  flying leg and in a replay of a flown one (`flownFlightView` reads the leg; none once the journey is deleted).
- **`--demo`**'s flown legs have cabins, phases, GSX services (North Atlantic's leg 2 without catering) and posted
  money, on a ship whose layout has a SimBrief profile when there is one. **`--journey <name>`** and **`--leg <n>`**
  open a journey's page at startup.

## Milestone 19d — fixes and conveniences (D-316, D-317)

Dave, after using 19c. **Free flights are never journey legs and legs are flown in loop order** (D-316): both were
asked and kept.

- **Sidebar:** clicking Journeys always shows the list, closing a journey's page or the form (an unsaved form is
  dropped, as Cancel drops it).
- **Clone This Journey** (a button on each card, any state): New Journey filled from the journey: layout, start, legs,
  connecting legs, skipped digits. The name is blank; the starting number is the one New Journey offers, since numbers
  are unique. The loop is already closed.
- **New Journey / Edit legs:**
  - **Save Airport**, a button to the right of the add-a-leg row's field, does what Enter does.
  - **A closed loop** (the last leg ends at the start) has no add-a-leg row and no Close the Loop. Changing the last
    leg's airport (or removing it) opens the loop again and both come back. Edit legs on a closed loop adds legs the
    same way: change the last leg first.
  - **Reverse Legs** (loop closed, no leg flown or planned): the same stops the other way round from the same start.
    KSAN → KSLC → KOAK → KPHX → KSAN becomes KSAN → KPHX → KOAK → KSLC → KSAN. A connecting chain stays one chain,
    entered from its other end: KBOS → CYYR → BIKF → EIDW becomes EIDW → BIKF → CYYR → KBOS (reversed leg k, k ≥ 2,
    is connecting when old leg n − k + 2 was). Flight numbers follow the new directions.
- **A journey's page:**
  - **Maps on the dark tiles:** Whole journey draws the loop on the Flights map's tiles, flown legs as their stored
    tracks in the altitude colours, like Flights' map (D-327; a flown leg with no stored track keeps a solid line in the
    journey colour along its great circle), legs to fly gray dots along great circles. **A leg to fly** gets a map too: its great circle in
    gray dots. With no CARTO key the whole journey keeps the tile-less loop map. The list cards' mini maps are
    unchanged (D-312).
  - **Ships at a leg's origin:** each unflown leg lists, in the list under its line and in its panel, the ships of the
    layout parked at its origin that are on no journey and have no planned flight, plus the journey's own ship when
    it's there (a connecting leg: only the journey's own ship). A ship is **clickable** when it can fly that leg now:
    a planned journey, any leg that isn't connecting; a paused one, its next leg; a flying one, its next leg with its
    own ship, while that leg isn't planned. Clicking starts (or resumes) the journey with that ship on that leg and
    opens Your Flight's form for it. The others are shown dimmed.
  - **Starting on a chosen leg:** with nothing flown, a planned leg is the next leg, so a ship clicked on leg 4 starts
    there even when leg 2 leaves from the same airport. Closing the form without dispatching leaves the ship on the
    journey, its next leg the first chain start at its airport (as Start).
- **Red buttons:** every Cancel and Delete, and Return airplane, in `Theme.bad`. Delete asks in a popup ("Delete Around
  the World?" with what stays), its buttons Keep it and a red Delete; Cancel flight's question uses the same popup.

## As built in 19d (0.29.0, D-316, D-317, D-318)

- **Starting on a chosen leg** (`journey_store.*`): `canStartAtLeg(j, i, icao)` is true while nothing is flown or
  planned, for a leg that starts a chain at the ship's airport. `nextLegPlan(..., chosenLeg)` plans that leg instead
  of the derived one, and planning (`journeyLegRefusal`) accepts it under the same rule. With nothing flown, a planned
  leg is the journey's next leg (`deriveState`), so the form's reopen check and Live's line follow it.
- **Great circles** (`geo.h`, `greatCirclePoints`): points by spherical interpolation, longitudes in [−180, 180].
- **New Journey** (`NewJourneyModel`): `loopClosed` hides the add row; `reverseLegs()` (while `canReverse`: closed and
  nothing locked); `cloneFrom(id)` starts from `clear()` (blank name, offered starting number) and copies the layout,
  start, legs, connecting flags and skipped digits. Save Airport (the add row only, takes no focus) and Reverse Legs
  (beside the totals) on the form; Clone This Journey under each card's pill.
- **A journey's page** (`JourneyPageModel`): each leg to fly's `ships` ({airplaneId, text, clickable}), in the list
  as links under its sub line (rows with ships are taller) and in its panel as "Parked at KBOI:" with a button per
  ship (filled when clickable). `flyLeg(leg, ship)` starts (planned) or resumes (paused) with that ship, or does
  nothing (flying), then `flyRequested` opens `DispatchModel::openForJourneyLeg(ship, leg)`. It refuses before
  writing while another flight is planned. A flying journey's own ship stays clickable on any chain start at its
  airport while nothing is flown or planned, so closing the form and clicking again works; a paused journey's
  connecting next leg lists idle ships too (D-318). `routeLegs` gives
  `RouteMap` the legs on the tiles: flown legs a line (a point per 50 nm), legs to fly gray dots (about 300 for the
  whole loop, 41 for one leg). `RouteMap` fits them with longitudes unwrapped along the loop, so a loop across the
  antimeridian is framed across it.
- **The sidebar** emits `navClicked` on every click; Journeys calls `JourneysPage.showList()`.
- **Red:** `SecondaryButton`'s `tone: Theme.bad` on every Cancel and Delete; `DangerButton.qml` (filled red) and
  `ConfirmDialog.qml` (question, detail, Keep it, the red button; Esc keeps) for Delete on a journey's page and
  Cancel flight on Your Flight.

## Left to the builder

Table and column names, the migration, the models' shapes, the exact fold rule for flown legs, the mini maps'
rendering (the SummaryMap's), how Live shows that a flight is a journey leg (a line in the header is enough).

## Milestones

- **19a — Foundation:** the migration and the core (rules, states, start/pause/resume, full and connecting loads,
  the settle link, diversions, measurements and gap filling) with tests; `AirlineSession` calls; Continue Journey on
  the Fleet card; a bare Journeys sidebar entry and empty page so the screens have a home.
- **19b — The Journeys list and New Journey / Edit legs.**
- **19c — A journey's page.**
- **19d — Fixes and conveniences** (D-316): the sidebar, Clone, the form's buttons, maps on tiles, ships per leg,
  red buttons and the Delete popup.

One after another, each in its own session (D-121), on `main` (D-038): 19b and 19c share the build, the app's
wiring and the test run, so running them in parallel would need worktrees (Dave, 2026-12-01).
