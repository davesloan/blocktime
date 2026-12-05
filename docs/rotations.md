# Rotations and background flying (milestones 21–25)

Designed with Dave on 2026-12-04 (the rotations brainstorm). Builds on `docs/journeys.md`: a rotation is a complete
journey (D-307). Supersedes design.md sections 7 and 8 where they disagree, and D-011 (timetable-free loops).
Mockups Dave approved: `docs/mockups/m21-flight-board.html` (the Flight Board, v4) and `docs/mockups/m21-live-view.html`
(a background flight, v3).

## Intent

The background airline should **feel real and be worth watching**, not just money arriving (Dave). Every background
flight is a flight he can click and watch like his own, on a map and in Your Flight's header. Each ship is **its own
living thing**: it flies its own day, rolls its own delays and reports back to a dispatcher. The day runs like a real
airline's: a schedule made each morning, small delays absorbed by slack, bigger ones carried into the next legs, rare
cancellations and diversions that dispatch works around. When Dave takes over a leg, it should feel like he **literally
flew that leg of the rotation** instead of BlockTime doing it.

## Goals

- **Assign ships to a complete journey,** which makes it a rotation: at most **one ship fewer than its legs** (4 legs,
  3 ships; Dave).
- **A dispatcher** that makes each ship's schedule once a day and freezes it; **estimates move, schedules don't**.
- **Ships that fly their day** in the background: varied times, delays rolled at each departure, rare events, real
  weather when it's known, the curfew. Same results whether the app was open or not.
- **The Flight Board:** a map of every ship, then Now (one row per ship), Later today and Earlier today.
- **The live view** of any background flight: Your Flight's header, the map, the leg card, the money card and the
  ship's day.
- **Taking over** a leg: fly a parked ship's leg, claim one in the air, or reset it; hand the ship back with Done for now.
- **Settling** background legs with the same money as Dave's flights, plus admin fees (D-292).
- **About 4 in 5 legs on time** (within 15 minutes) across the airline, most lateness carried over from earlier legs,
  like a real US airline (Dave). A test checks it.

## Non-goals

- **Something to spend money on.** Dave: its own brainstorm later (D-290 is still open).
- **Penalties for arriving early or late**, on background legs or Dave's own flights. Raised by Dave, parked until
  after rotations (it goes against design rule 2 and the roadmap's "Punishing Dave" anti-goal, so it needs its own
  decision).
- **One-off background flights** (design.md §7): later. There's no recording to replay for a leg Dave never flew.
- **Crew or maintenance tracking.** Every leg gets a fresh crew (Dave); a technical delay is a random roll with no
  maintenance behind it.
- **Editing a running rotation.** Its legs are a complete journey's, all flown and locked; re-measuring is a non-goal in
  `journeys.md`. To change a loop, clone the journey, edit it and fly the new one. Supersedes design.md §7's "edit it
  once, every plane follows".
- **Spacing ships across rotations.** The 30-minute rule is within one rotation; a hub has many flights at once.
- **Background hours counting** toward slots or the logbook (design.md §6, D-114: unchanged).

## Anti-goals

- **Losing Dave's event logs.** They are the real time he invested. The careful tests stay there (D-008, D-224).
- **Different results depending on whether the app was open.** Catch-up and live running are one calculation.
- **Weight beside the sim.** The background airline is paused while Dave records a flight.
- **Punishing Dave:** no money penalties for delays, cancellations or diversions.

## Constraints

- The database rules (CLAUDE.md, D-078, D-090). History is facts: a departed leg's timeline and a settled leg's money
  are written once.
- **One thread, one timer** (Dave, after discussing a thread per ship): the background engine runs on one worker
  thread, off the UI thread. It never touches Qt objects directly; the screens get its state through queued calls, as
  with the recorder.
- The MVP is for Dave (D-099): happy path for the config files (the rates of delays and events live in one).
- **Money is no longer guarded more than other bugs** (Dave, 2026-12-04): a money bug is fixed by fixing the rule and
  pricing again from the logs, as migration 16 did. What can't be rebuilt is guarded: Dave's event logs, and each
  background leg's stored rolls (they are its log). This revises D-174's "except money"; CLAUDE.md's working style
  changes with it.

## Approaches considered (for what a background leg is)

| | Approach | Trade-off | |
|---|---|---|---|
| A | **Store each leg's timeline; replay Dave's recording through it.** At departure the ship rolls the leg's whole timeline (when each phase starts, every delay and event with its cause and the weather used, gates, load, money) and stores it once. Where the plane is comes from mapping the leg's clock onto Dave's recording of that leg, phase by phase. | A small, honest record that can be priced again; the live view follows Dave's real flight. Needs a mapping layer and tests that stretched or squeezed phases line up. | **Chosen** (Dave) |
| B | A full recorder-style event log for every background leg, so every existing reader works unchanged | Dave's logs are about 4 MB a flight: around 500 MB a day at 20 ships, kept forever (D-224), generated during catch-up; logs would no longer mean "happened in the sim" | |
| C | A simple model: even speed along the great circle, a standard climb and descent profile | Simplest, but it doesn't fly Dave's route or climb where he climbed, and the header shows numbers that never happened | |

## How it works

### Rotations

- A **complete** journey's page gets **Assign ship**: idle (Inactive) ships of the journey's layout parked at the origin
  of one of its non-connecting legs. At most **legs − 1** ships (Dave). A ship on a journey can't be assigned.
- **States** (design.md §7): **Inactive**, **Active** (on a rotation, flown in the background), **Paused** (keeps its
  rotation, but it's Dave's for free flights; it finishes its current leg first). A paused ship resumes from any
  airport of its rotation where it's parked (a non-connecting leg's origin).
- **Remove** takes a ship off the rotation after its current leg; it becomes Inactive where it parks.
- The rotation keeps the journey's legs, flight numbers, connecting chains and measurements. **Belly cargo** is an
  option on the rotation for its passenger layouts (design.md §7, D-089), on by default (Claude's call); BBJ2 and
  freighter rotations don't offer it.
- **BBJ2 rotations fly VIP**, as their journey legs did (D-308), not charter (Claude's call: design.md §12 allows both,
  but the journey measured VIP, and a charter's earnings don't depend on anything flown).
- **Deleting:** a journey can't be deleted while ships are assigned to it, nor once it has flown background legs:
  their history points at its legs and its flights (the live view of a flown leg replays them). Its page says why
  (Claude's call; a way to hide old rotations can come later if they pile up).
- **Assigned mid-day:** the ship is planned at once (a re-plan, below), not at the next morning's dispatch.

### The dispatcher

Once a day per ship, it makes that ship's schedule and freezes it.

- **When:** at **5:30 AM local** time where the ship spent the night (Claude's call: rotations cross time zones, so
  there's no single moment). The first passenger departure is at 5:30 AM at the earliest (boarding before it). A ship
  still flying then (a connecting chain through the night) gets its day when it blocks in; a ship Dave is holding
  then gets its day when he hands it back. "Today" on the board is each ship's own day.
- **How full:** back to back from the first departure until the curfew stops it: about 7 legs on a loop of 1:45 legs
  (Claude's call, following Dave's design). A **freighter's** day has no curfew: it runs 24 hours from its dispatch,
  its last departure before the next 5:30 AM there (Claude's call).
- **Each leg:** the **block time** of Dave's journey flight of that leg; then the **ground time** before the next leg,
  as `journeys.md` measured it: deboarding + the longer of catering and refuelling + boarding (a connecting stop: only
  the longer of catering and refuelling), gaps filled as `journeys.md` says; plus **20 minutes of slack** per leg (Dave).
  No crew rest: every leg has a fresh crew.
- **The curfew** (design.md §7): no passenger departure between 11 PM and 5:30 AM local at the departure airport;
  freighters fly any time; a connecting chain's legs after its first may depart through the night (D-307).
- **Spacing** (Dave): within one rotation, no two ships arrive, turn around or depart **within 30 minutes of each other
  at the same airport**. The later ship is held at its previous airport until the spacing works. Read strictly
  (Claude's call): one ship's whole time on the ground there, block in to block out, stays 30 minutes clear of
  another's, which also keeps the gate from Dave's journey flight free. Applied **when a day is made or re-planned
  only**: during the day a delay may bring two ships closer, and nothing waits for it, so the ships stay independent of
  each other while they fly (the engine moves each one on its own).
- **Load sheets** are rolled for every leg when the day is made (design.md §9's bands by departure time; belly cargo by
  the rotation's option), and never above what Dave's journey flight of that leg carried, per cabin and in cargo (a leg
  where SimBrief cut the load stays cut; Claude's call). A connecting chain's load is rolled at its first leg and carried through; its cargo limit is
  the lowest cargo any leg of the chain carried on the journey (D-307).
- **Frozen:** the scheduled departure and arrival of each leg never change on the day. What moves are the **estimates**
  (next section). The schedule only changes through a **re-plan**.

### Ships and the engine

- **One worker thread, one timer.** Every minute the engine moves each ship object to now. Catch-up is the same call,
  from wherever each ship was to now, however long that is: each ship runs its day; the dispatcher makes the next day
  as each ship reaches it.
- **Paused while Dave records** (Dave): from Start Recording (`flight_accepted`) until the flight ends
  (`flight_finished`), nothing moves; catch-up runs after. Each leg's money is still dated when the leg happened.
- **Seeded rolls:** every roll is seeded from the ship, the leg and its scheduled departure, so an interrupted
  catch-up comes out the same the second time (Claude's call).
- **At each departure** a ship rolls the leg's timeline: its varied times, its delays and events, the weather that
  drove them. The timeline is stored at once; from then on the leg only plays out.
- **Estimates:** a late arrival pushes the next departure's estimate to the arrival plus the measured ground time; the
  slack absorbs what it can. A flight never departs before its scheduled time (it waits at the gate).
- **Where the plane is** (approach A): the leg's clock maps onto Dave's recording of that leg phase by phase (20 minutes
  into this cruise is the same share of the way through his cruise). `ReplayTimeline` already loads a flight with
  offsets, finds where each phase starts (`offsetOf`) and seeks (`flight_replay.h`). Holding inserts a pause before
  descent; a diversion leaves the recording and flies a straight line (no recording exists).
- **At block in** the leg settles: the ship's location and fuel on board change as Dave's flights do, and its money is
  posted.
- **Gates:** the gates Dave parked at on his journey flight of that leg (`origin_parking`, `arrival_parking`; e.g.
  "Gate F5", "Spot 17") (Claude's call; SayIntentions only assigns gates to Dave's flights).
- **Fuel:** the journey flight's fuel used, varied with the time in the air; fuel stays in the tanks as for Dave's
  flights (design.md §11), so the fuel charged is the fuel added (Claude's call; the full-load journey flight is the
  worst case).

### Delays and events

Rolled at each departure, from rates in a config file. Every number is a starting value, tuned by the calibration test.

**Variation on every leg** (mostly late, as real airlines see it; Dave: "averages are good"):

| What | Varies |
|---|---|
| Taxi out | Dave's median at that airport (D-212's rule), usually within a few minutes, now and then 10–20 min longer, never much shorter |
| Taxi in | Dave's median, ± 2–3 min |
| Time in the air | The journey flight's, ± about 5% (winds) |
| Ground services | The measured times, ± a few minutes |

**Delays:**

| Delay | Trigger | How often | Effect |
|---|---|---|---|
| ATC ground hold | Random, far likelier when the destination's weather is bad | ~5% of legs; ~30% with a bad forecast at the destination for the arrival (low cloud, poor visibility, storms) | 10–45 min at the gate |
| Technical delay (Dave) | Random | ~4% of legs | 15–60 min at the gate; ~1 in 300 legs 2–4 h, cancelled if it runs into the curfew |
| Crew ill or timed out (Dave) | Random | ~0.3% of legs | 2–3 h for a reserve crew; cancelled if it runs into the curfew |
| Holding at the destination | The destination's weather | ~3%; ~35% with a bad forecast | 10–30 min before the descent; the board shows HOLDING |

**Rare events:**

| Event | Trigger | How often | Effect |
|---|---|---|---|
| Weather cancellation | Severe weather at either end (storms with low cloud, freezing rain, heavy snow) | ~25% of legs into it; never without it | Cancelled; re-plan |
| Diversion | Mostly the destination's weather; a tiny random rate | ~0.1% normally; ~5% into severe weather | Lands at the nearest airport with a long enough runway; re-plan |
| The curfew | Delays push a departure past 11 PM | Follows from the delays | The remaining legs are dropped for the day |

**Weather:** NOAA's Aviation Weather Center API (aviationweather.gov, free, no key, worldwide; checked 2026-12-04):
- **App open:** the destination's TAF for the arrival time and the origin's latest METAR.
- **Catch-up:** the METARs for that hour, which reach at least 3 days back (72 h returned 73 reports for KSLC).
- **Further back, or no answer:** the base rates alone.

**Money:**
- **Delays:** no penalty. A longer block time costs more pilots, attendants, maintenance and lease, as today.
- **A cancelled leg:** earns nothing and costs nothing.
- **A diversion:** the diverted leg is paid as flown; the leg on to the original destination carries the same
  passengers, so it has costs and no fares (a rare loss, D-289).

**Calibration** (Dave): a test runs a simulated month for a few rotations and checks that about 4 in 5 legs arrive
within 15 minutes of schedule, with most of the lateness carried over from earlier legs. If it's off, the rates change,
not the code.

### Re-plans

Dispatch amends a ship's schedule only when the ship can't fly its next leg as written (Dave: "in a real airline
dispatch would amend the schedule"). A re-plan plans the rest of that ship's day **from where it is and when it's next
free, in loop order**, with the same rules as the morning; the other ships stay frozen and the re-planned one is held
for spacing.

| Happens | Re-plan |
|---|---|
| Weather cancels a leg | The ship stays at the origin; it flies the same leg once the weather clears, with a fresh load |
| A diversion | A paying leg from the diversion airport to the original destination (a straight line), then on round the loop |
| The curfew | The legs that can't depart are dropped; the next morning's dispatch carries on from where the ship is |
| A ship assigned or resumed mid-day | Planned at once |
| Dave hands a ship back late | Just a late hand-back: the next departure's estimate moves. A re-plan only if the curfew now drops legs |

Everything else (a late inbound, a crew or technical delay, holding) is a **delay**: the schedule stands and the
estimates move.

### Taking over

From the Flight Board, the live view or the ship's Fleet card (D-144, adjusted):

- **Fly this leg** (the ship is parked): Dave flies the leg's flight number with the **load sheet the dispatcher
  rolled**. It's his flight: hours, logbook, recording, debrief, and no admin fees. Your Flight's header compares his
  times with the leg's schedule. The curfew doesn't apply to him.
- **Claim** (in the air): it lands and settles as a background leg, then waits at the gate for Dave to fly its next leg.
- **Reset** (in the air, more than 40 nm from the destination): the leg is undone (it never reaches block in, so it
  earns nothing) and the ship is back at its origin for Dave to fly that leg.
- **At Gate Turnaround** keeps the ship his, with the rotation's next leg queued (its number and load sheet).
- **Done for now** hands the ship back where it's parked (D-144). If that's the leg's destination, the next leg's
  estimate is simply later or earlier; deboarding happened in the sim, so its ground time counts only catering or
  refuelling and boarding (Claude's call). If he parked somewhere else, he flies it to a rotation airport first, as with
  a paused journey.

### Screens

**The Flight Board** (mockup `m21-flight-board.html` v4): a sidebar screen after Journeys. Greyed when there are no
rotations and no journeys (D-144).

- **The map**, full width: every ship. In the air, a solid plane pointed along the great circle to its destination,
  labelled with flight and phase; at the gate, an outlined plane, nose towards its next destination. Rotation ships in
  the rotation colour, journey ships in the journey colour. Hovering a plane lights its rows, and the other way round.
- **Three boards of one width with the same columns**, split-flap like the dispatch report's board: SHIP, FLIGHT
  ("CCR 1306"), FROM, TO, GATE, DEP, ARR, then a status and a time, then the rotation's name and layout.
  - **Now:** one row per ship, journey legs waiting for Dave first (violet, "YOUR LEG"). In the air its current leg, at
    the gate its next one. STATUS: DEBOARDING, AT GATE (catering and refuelling), BOARDING, PUSHBACK, TAXI OUT, CLIMB
    FL260, CRUISE FL350, DESCENT, HOLDING, APPROACH, LANDED, TAXI IN, DELAYED, CANCELLED, DIVERTED. EXPECTED is the next
    time that matters (departure at the gate, arrival in the air), green on time, amber late. GATE is the gate it's at
    or due at.
  - **Later today:** every leg still to fly today that isn't on Now, by scheduled departure. REMARKS ON TIME or
    DELAYED, EXP DEP the estimated departure; GATE the departure gate. No cancellations ahead of time: a ship checks the
    weather only at departure.
  - **Earlier today:** folded; the legs flown today, STATUS ARRIVED or ARRIVED LATE, ARRIVED the time it parked
    (amber more than 15 minutes late), GATE where it parked.
- **Times** in Dave's local time, AM / PM (D-264). **On time** means within 15 minutes of schedule (US DOT; Claude's
  call, Dave agreed to the target).
- Rows flip only when they change, and not at all while Dave records (D-144). The map moves once a minute (no
  continuous animation).
- Clicking a ship's row (or its plane) opens its **live view**; a YOUR LEG row opens the journey's page.

**The live view** (mockup `m21-live-view.html` v3): replaces the board, with **← Flight Board** back.

- A bar: the ship, its layout, the rotation and "leg 2 of 4"; **Claim** and **Reset** on the right (or Fly this leg
  when parked).
- **Your Flight's header, unchanged**, fed by the mapped replay; the arrival estimate measured against the leg's
  schedule.
- **The map:** the track so far in the altitude colours, the rest as dots to the destination, the plane where it is.
- **The leg card:** schedule (departure and arrival, scheduled against actual or expected), gates, the load sheet
  (cabins, bags, cargo, souls on board), and the leg's own log (boarding, pushback, takeoff with runway, cruise, next
  step), with any delay and its reason.
- **The money card,** under the leg card: every line as dispatched with its working, the same lines as Dave's flights,
  admin fees last, then the net (admin fees shown: Dave didn't ask to hide them).
- **The ship's day,** under the map: all its flights today in order, split-flap. Flown ones dimmed with the time they
  arrived and clickable; the one in the air tinted; the ones to come; then where its day ends.
- **A flown leg** opens the same screen finished: the header at block in (D-154), the whole track and no plane, actual
  times, settled money.

**A rotation's page** (a complete journey's page): Assign ship, the belly cargo option, its ships (with Pause and
Remove), and its background legs by day with on-time and money (Claude's call).

**Fleet:** a ship on a rotation has the rotation border and ribbon (`Theme.rotation`, already there); its main button
opens its live view.

**Money:** background legs are grouped as **one line per rotation per day** ("West Coast Hops - Reverse · 4 Dec · 11
legs · +$4,620"), opening to the legs behind it (Claude's call: about 15 lines per leg would flood the screen).
Flights stays Dave's logbook: background legs don't appear there.

### Money (D-292, recorded 2026-11-30)

Background legs run the same calculation as Dave's flights (`pricing.h`, `rates.yaml`), plus **ADMIN FEES**, worked out
from block hours and distance, which shrink as Dave's hours grow, to about 500 h. An average leg nets about $250–500
at first, rising to about $1,200; a full network adds about 2–3× Dave's own earnings, with a ceiling of about
$10–15M a year at 20 ships. Example from the mockup: KPHX–KOAK at 171 passengers, fares and cargo $26,595, costs
$10,995, admin fees $15,180, net +$420.

**The per-leg nets govern, as designed** (Dave, 2026-12-04). With full days (about 7 legs a ship) a 20-ship network
would earn more than D-292's yearly figure, but that is the worst case: 20 slots take 180 hours of Dave's own flying,
and every rotation is a journey he flew in full first. Those growth gates keep the money in check. Money is a reward
that makes the time he puts in feel worth it without being too easy; it isn't the goal of the game. The admin fees
are pinned to the per-leg nets, not to a yearly ceiling.

### Data (approach A; the plans settle names and migration numbers)

- **A ship on a rotation:** the journey and the ship, the ship unique (one rotation per ship), paused or not. A ship
  can't be on a journey and a rotation at once (checked in code with a test, as `journeys.md` does for flight numbers).
- **The rotation's belly cargo option** on the journey.
- **A ship's day:** each scheduled leg with its scheduled departure and arrival and its load sheet. Original scheduled
  times are kept (on-time is measured against them); a re-plan replaces legs not yet departed.
- **A departed leg's timeline,** written once at departure: phase start times, delays and events (kind, minutes, cause,
  the weather report used), gates, fuel. Its outcome (arrived, cancelled, diverted, reset) and block times.
- **A settled leg's money lines,** each a `ledger_line` as with Dave's flights.
- No row copies what the journey's flights already hold (D-307's approach 1).

## As built in 21 (0.31.0, D-338, D-339)

- **Tables** (migration 20, `docs/database.md`): `rotation_ship` (paused, removing, active_since), `ship_day` (one per
  dispatch, even empty), `scheduled_leg` and `scheduled_leg_cabin` (the frozen day and its load sheet),
  `background_leg` and `background_leg_phase` (a departed leg's rolled timeline, kept for good: `scheduled_leg` can't be
  deleted under it), `background_leg_settlement` and `background_leg_money_line` (its ledger lines), and
  `journey.belly_cargo`.
- **Config:** `rotations.yaml` next to `rates.yaml` (dispatch 5:30, curfew 23:00, slack 20 min, spacing 30 min, on time
  within 15 min, the variation, the admin fees). Without it the engine doesn't run and the rotation section says why;
  `--demo` uses the built-in numbers.
- **The engine** (`rotation_engine`): stateless; each call reads every ship and applies the earliest due event (settle,
  free, drop a paused or curfew leg, depart, dispatch), each in its own transaction, ties to the lower ship number. One
  call over three days writes the same rows as a call every 30 minutes (`blocktime-rotations --check-steps`). The app
  runs it on a worker thread every minute with its own connection, skips while the newest flight file is open, and
  runs at once after a page action.
- **Rolls:** splitmix64 seeded by FNV-1a of purpose, ship, leg and scheduled departure; taxi medians as of the
  scheduled departure; Dave's hours (the admin ramp) as of the block in.
- **Admin fees:** `(per_block_hour × h + per_nm × nm) × ramp`, the ramp from 1 at 0 h to `share_at_ramp_end` at 500 h.
  Tuned on a 1:45, 560 nm leg at **85%** loads (the rolled average; 95% left real legs about $1,900 short): narrowbody
  3435/h + 10.67/nm → 0.9315, widebody 6856/h + 19.63/nm → 0.9655. A 3-day run of Dave's West Coast Hops nets about
  $440 a leg. **Long legs aren't tuned:** the demo's 1,250–3,000 nm legs lose $1k–$34k each; Dave left that to milestone 24's calibration (2026-12-05).
- **Screens:** Money groups background legs into one row per rotation per local day ("Name · 4 Dec · 6 legs"), opening
  to its legs; ledger dates are local. A complete journey's page has a Rotation section (ships with Pause, Resume and
  Remove; Assign ship; belly cargo; the last 14 days of legs with on-time counts and money). Fleet cards of rotation
  ships are teal with "Flying <name>" and a disabled On Rotation button (paused: Fly). Background legs never appear in
  Flights or count as Dave's hours.
- **Tools:** `blocktime-rotations` (README) runs a scratch copy forward and prints every leg.
- **Limits:** Pause, Remove and the belly cargo option take effect when the engine next runs, so one clicked during a
  recording applies from the recording's start. A paused ship still in the air can't be flown until it parks.

## As built in 22 (0.32.0, D-340, D-341)

- **The read** (`flight_board`): `flightBoard(db, catalog, icao, now, onTimeMin)` returns Now, Later today, Earlier
  today, the planes and the airports for one moment, from the rotation tables, the journey flights' facts
  (`rotationFacts`), their flight plans (the cruise level) and stored tracks. It writes nothing. Each ship's "today" is
  its latest `ship_day`; a departed leg whose block in has passed counts as arrived, settled or not, so Now and Earlier
  agree between engine runs.
- **Statuses:** in the air (block out to block in) from the leg's stored phases: PUSHBACK, TAXI OUT, CLIMB FL350,
  CRUISE FL350, DESCENT, APPROACH, LANDED, TAXI IN (no level without a flight plan). At the gate from the next leg's
  measured services: DEBOARDING for the deboarding minutes after block in, BOARDING from the estimated departure minus
  the boarding minutes, AT GATE between (always, before a connecting leg). PAUSED for a paused ship that has parked,
  NIGHT STOP when its day has no legs left. GATE is the parking name's last word: at the gate the one it parked at,
  in the air the one it's due at, in Later the departure gate, in Earlier where it parked.
- **Estimates** (`board_estimates`): in the air the stored block in; each leg still to fly departs at the later of its
  schedule and the previous estimate plus its measured ground time. Late is more than `on_time_min` (15); an on-time
  ARRIVED is dimmed, as in the mockup.
- **The map** (`board_map`, `FleetMap.qml`): a ship under way sits along the journey flight's stored track by share of
  airborne time (the great circle without one; the date line crossed the short way); taxiing it sits at the airport.
  Filled while under way, outlined at the gate, pointing at its next destination (or along the leg that brought it,
  for a night stop). The airports are framed once; the map pans by dragging, and the wheel scrolls the page. With no CARTO key, a plain panel with the same planes. The tile
  plugin is `DarkTiles.qml`, shared with RouteMap.
- **The model** (`FlightBoardModel`): three keyed `BoardListModel`s. Same keys in the same order update changed rows
  in place, so only their changed cells flip (`BoardRow.qml`'s cells, each with a timer that runs only while it flips);
  new or missing keys rebuild that board without flips. Refreshed by a 60 s timer and the worker's `advanced`, on the
  UI thread with the app's connection; not at all while a recording is open (D-144).
- **The screen:** the sidebar's Flight Board after Journeys, greyed until a rotation has a ship; `--page 4`, Money
  `--page 5`. A row or plane click opens the rotation's page (until 23's live view). Below the board's 1,564 px the
  page scrolls sideways (the default 1300 px window; it fits a maximized 1920×1080 window).

## Left to the builder

- Names, tables and migrations; how the schedule, timeline and outcome rows split.
- The admin fees formula, pinned by tests to D-292's targets.
- The phase-by-phase mapping onto the recording, and how holding and a diversion's straight line are drawn.
- The exact random distributions, within the ranges above; the config file's name and shape (happy path, D-099).
- How "bad" and "severe" weather are read from a TAF or METAR (ceilings, visibility, weather codes).
- Choosing the diversion airport (nearest with a long enough runway, from the airport table).
- Where Fly this leg, Claim and Reset sit on the Fleet card.
- The Flight Board's behaviour with no network for the map tiles (as the other maps).

## Milestones (approved by Dave, numbered 21–25; each its own session, D-121)

1. **21 — The engine.** Rotations from complete journeys (Assign ship, Pause, Remove, legs − 1); the dispatcher's day
   (block and ground times, slack, curfew, spacing, load sheets); ships flying it with the small variation only;
   catch-up and the one-minute timer, paused while recording; stored timelines; settling with admin fees; Money's
   grouped lines; the rotation page's history; the Fleet card's border. Checked with a developer command that runs a
   scratch copy of Dave's airline forward a few days, and with tests.
2. **22 — The Flight Board:** the map, Now, Later today, Earlier today, flips, the sidebar entry.
3. **23 — The live view:** the mapped replay feed, the header, map, leg and money cards, the ship's day, flown legs.
4. **24 — Delays and events:** ATC holds, technical and crew delays, holding, cancellations, diversions and their
   re-plans, real weather, the calibration test.
5. **25 — Taking over:** Fly this leg, Claim, Reset, At Gate Turnaround and Done for now with a rotation ship; journey
   legs on the board.

Why this order: after 21 ships fly and money arrives (a thin slice, as the roadmap prefers); 22 and 23 make it
visible; 24 makes it lively; 25 ties Dave's own flying into it. Until 25, Pause is how Dave flies a rotation ship.
